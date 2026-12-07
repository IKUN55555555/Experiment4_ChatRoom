#include "clientsession.h"
#include "chatserver.h"
#include "../common/protocol.h"

#include <QTcpSocket>
#include <QThread>
#include <QJsonDocument>
#include <QHostAddress>

ClientSession::ClientSession(qintptr socketDescriptor, ChatServer *server)
    : m_fd(socketDescriptor)
    , m_server(server)
    , m_loggedIn(false)
{
    setAutoDelete(true);   // run() 结束后由 QThreadPool 回收
}

ClientSession::~ClientSession()
{
}

void ClientSession::enqueue(const QByteArray &frame)
{
    QMutexLocker locker(&m_mutex);
    m_outbox.append(frame);
}

void ClientSession::sendJson(const QJsonObject &obj)
{
    enqueue(Protocol::encode(obj));
}

QString ClientSession::name() const
{
    QMutexLocker locker(&m_mutex);
    return m_name;
}

QString ClientSession::displayName() const
{
    QMutexLocker locker(&m_mutex);
    return m_name.isEmpty() ? QStringLiteral("未登录") : m_name;
}

QString ClientSession::peer() const
{
    QMutexLocker locker(&m_mutex);
    return m_peer;
}

bool ClientSession::isLoggedIn() const
{
    QMutexLocker locker(&m_mutex);
    return m_loggedIn;
}

void ClientSession::markLoggedIn(const QString &name)
{
    QMutexLocker locker(&m_mutex);
    m_name = name;
    m_loggedIn = true;
}

void ClientSession::run()
{
    QTcpSocket socket;
    if (!socket.setSocketDescriptor(m_fd)) {
        m_server->postLog(QStringLiteral("ERR"),
                          QStringLiteral("会话初始化失败：无法接管套接字描述符 %1").arg(m_fd));
        m_server->removeSession(this);
        return;
    }
    socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);

    const QString peer = QStringLiteral("%1:%2")
            .arg(socket.peerAddress().toString())
            .arg(socket.peerPort());
    {
        QMutexLocker locker(&m_mutex);
        m_peer = peer;
    }

    m_server->postLog(QStringLiteral("INFO"),
                      QStringLiteral("会话线程启动：线程 0x%1，客户端 %2")
                      .arg(QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()), 16), peer));

    Protocol::FrameReader reader;
    QByteArray buffer;

    // 每连接一个工作线程：读、解析、写都在本线程完成，UI 线程只负责展示日志
    while (m_stop.loadAcquire() == 0) {
        // 1) 发送主线程（广播 / 私聊）投递过来的待发帧
        QList<QByteArray> pending;
        {
            QMutexLocker locker(&m_mutex);
            pending.swap(m_outbox);
        }
        for (int i = 0; i < pending.size(); ++i)
            socket.write(pending.at(i));
        if (!pending.isEmpty())
            socket.flush();

        if (socket.state() != QAbstractSocket::ConnectedState)
            break;

        // 2) 带超时读取，超时立即返回，不阻塞线程池
        if (socket.waitForReadyRead(20)) {
            buffer.append(socket.readAll());
        } else if (socket.state() != QAbstractSocket::ConnectedState) {
            break;
        }

        // 3) 解析所有完整帧（可能一次收到多条，也可能是半条）
        while (true) {
            QJsonObject obj;
            int consumed = 0;
            const Protocol::FrameReader::Result r = reader.next(buffer, &obj, &consumed);
            if (r == Protocol::FrameReader::NeedMore)
                break;
            if (r == Protocol::FrameReader::Error) {
                m_server->postLog(QStringLiteral("ERR"),
                                  QStringLiteral("协议解析失败，主动关闭连接 %1").arg(peer));
                m_stop.storeRelease(1);
                break;
            }
            buffer.remove(0, consumed);
            m_server->postLog(QStringLiteral("RX"),
                              QStringLiteral("收包 ← %1：%2")
                              .arg(displayName(),
                                   QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact))));
            m_server->processFrame(this, obj);
        }

        if (buffer.size() > int(Protocol::kMaxFrameSize) + 4) {
            m_server->postLog(QStringLiteral("ERR"),
                              QStringLiteral("缓冲区超限，关闭连接 %1").arg(peer));
            break;
        }
    }

    if (socket.state() != QAbstractSocket::UnconnectedState) {
        socket.disconnectFromHost();
        if (socket.state() != QAbstractSocket::UnconnectedState)
            socket.waitForDisconnected(300);
    }

    m_server->removeSession(this);   // 清理用户表并通知其他客户端
}
