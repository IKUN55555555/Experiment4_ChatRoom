#include "chatserver.h"
#include "clientsession.h"
#include "../common/protocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTime>
#include <QRegularExpression>
#include <QHostAddress>

namespace {

QJsonObject makeMessage(const QString &type)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), type);
    return obj;
}

QString compact(const QJsonObject &obj)
{
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

} // namespace

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent)
{
    m_pool.setMaxThreadCount(16);   // 线程池上限：最多 16 个连接并发处理
    m_stopping.storeRelease(0);
}

ChatServer::~ChatServer()
{
    stopServer();
}

bool ChatServer::isRunning() const
{
    return isListening();
}

quint16 ChatServer::listeningPort() const
{
    return serverPort();
}

int ChatServer::onlineCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_users.size();
}

int ChatServer::activeThreadCount() const
{
    return m_pool.activeThreadCount();
}

int ChatServer::maxThreadCount() const
{
    return m_pool.maxThreadCount();
}

bool ChatServer::startServer(quint16 port, QString *errorString)
{
    if (isListening())
        return true;

    if (!listen(QHostAddress::Any, port)) {
        const QString err = QTcpServer::errorString();
        if (errorString)
            *errorString = err;
        postLog(QStringLiteral("ERR"), QStringLiteral("服务器启动失败：%1").arg(err));
        return false;
    }
    postLog(QStringLiteral("OK"),
            QStringLiteral("服务器启动成功，监听端口 %1，线程池上限 %2 个线程")
            .arg(port).arg(m_pool.maxThreadCount()));
    emit stateChanged(true);
    return true;
}

void ChatServer::stopServer()
{
    if (!isListening())
        return;

    m_stopping.storeRelease(1);
    close();   // 停止监听，不再接受新连接

    QList<ClientSession *> sessions;
    {
        QMutexLocker locker(&m_mutex);
        sessions = m_sessions.values();
    }
    for (int i = 0; i < sessions.size(); ++i)
        sessions.at(i)->requestStop();

    m_pool.waitForDone(3000);   // 等待所有工作线程结束，避免退出时崩溃

    {
        QMutexLocker locker(&m_mutex);
        m_sessions.clear();
        m_users.clear();
    }
    m_stopping.storeRelease(0);

    postLog(QStringLiteral("WARN"), QStringLiteral("服务器已停止监听，所有客户端连接已断开"));
    emit userListChanged(QStringList());
    emit onlineCountChanged(0);
    emit stateChanged(false);
}

void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    ClientSession *session = new ClientSession(socketDescriptor, this);
    {
        QMutexLocker locker(&m_mutex);
        m_sessions.insert(session);
    }
    m_pool.start(session);
    postLog(QStringLiteral("INFO"),
            QStringLiteral("新连接接入（描述符 %1），已提交线程池，当前线程池活动线程 %2 个")
            .arg(socketDescriptor).arg(m_pool.activeThreadCount()));
}

void ChatServer::sendTo(ClientSession *session, const QJsonObject &obj)
{
    if (!session)
        return;
    session->sendJson(obj);
    postLog(QStringLiteral("TX"),
            QStringLiteral("发包 → %1：%2").arg(session->displayName(), compact(obj)));
}

bool ChatServer::registerUser(ClientSession *session, const QString &name, QString *error)
{
    QMutexLocker locker(&m_mutex);
    if (m_users.contains(name)) {
        if (error)
            *error = QStringLiteral("昵称“%1”已被占用，请换一个").arg(name);
        return false;
    }
    m_users.insert(name, session);
    session->markLoggedIn(name);
    return true;
}

void ChatServer::rejectLogin(ClientSession *session, const QString &reason)
{
    QJsonObject obj = makeMessage(Protocol::Type::LoginFail);
    obj.insert(QStringLiteral("reason"), reason);
    sendTo(session, obj);
    postLog(QStringLiteral("WARN"), QStringLiteral("登录被拒绝：%1").arg(reason));
}

void ChatServer::broadcast(const QJsonObject &obj)
{
    if (m_stopping.loadAcquire())
        return;

    const QByteArray frame = Protocol::encode(obj);
    int count = 0;
    {
        QMutexLocker locker(&m_mutex);
        count = m_users.size();
        QHash<QString, ClientSession *>::const_iterator it = m_users.constBegin();
        for (; it != m_users.constEnd(); ++it)
            it.value()->enqueue(frame);   // 每个会话只投递一次，保证不重复、不遗漏
    }
    postLog(QStringLiteral("BC"),
            QStringLiteral("广播 → %1 个会话：%2").arg(count).arg(compact(obj)));
}

void ChatServer::broadcastUserList()
{
    if (m_stopping.loadAcquire())
        return;

    const QStringList names = userList();
    QJsonArray arr;
    for (int i = 0; i < names.size(); ++i)
        arr.append(names.at(i));

    QJsonObject obj = makeMessage(Protocol::Type::UserList);
    obj.insert(QStringLiteral("users"), arr);
    obj.insert(QStringLiteral("count"), names.size());
    broadcast(obj);

    emit userListChanged(names);
}

QStringList ChatServer::userList() const
{
    QMutexLocker locker(&m_mutex);
    QStringList names = m_users.keys();
    names.sort(Qt::CaseInsensitive);
    return names;
}

void ChatServer::processFrame(ClientSession *session, const QJsonObject &obj)
{
    const QString type = obj.value(QStringLiteral("type")).toString();

    if (type == Protocol::Type::Login) {
        if (session->isLoggedIn()) {
            rejectLogin(session, QStringLiteral("当前连接已经登录"));
            return;
        }

        QString name = obj.value(QStringLiteral("username")).toString().trimmed();
        name.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]")), QString());
        if (name.isEmpty()) {
            rejectLogin(session, QStringLiteral("昵称不能为空"));
            return;
        }
        if (name.size() > 16) {
            rejectLogin(session, QStringLiteral("昵称不能超过 16 个字符"));
            return;
        }

        QString error;
        if (!registerUser(session, name, &error)) {
            rejectLogin(session, error);
            return;
        }

        QJsonObject ok = makeMessage(Protocol::Type::LoginOk);
        ok.insert(QStringLiteral("username"), name);
        ok.insert(QStringLiteral("time"), nowString());
        sendTo(session, ok);

        postLog(QStringLiteral("OK"),
                QStringLiteral("用户 %1 登录成功（%2），当前在线 %3 人")
                .arg(name, session->peer()).arg(onlineCount()));

        QJsonObject joinMsg = makeMessage(Protocol::Type::System);
        joinMsg.insert(QStringLiteral("text"), QStringLiteral("%1 加入了聊天室").arg(name));
        joinMsg.insert(QStringLiteral("level"), QStringLiteral("join"));
        broadcast(joinMsg);
        broadcastUserList();
        emit onlineCountChanged(onlineCount());
        return;
    }

    if (!session->isLoggedIn()) {
        QJsonObject warn = makeMessage(Protocol::Type::System);
        warn.insert(QStringLiteral("text"), QStringLiteral("请先登录后再发送消息"));
        warn.insert(QStringLiteral("level"), QStringLiteral("warn"));
        sendTo(session, warn);
        return;
    }

    if (type == Protocol::Type::Message) {
        QString text = obj.value(QStringLiteral("text")).toString();
        if (text.trimmed().isEmpty())
            return;
        if (text.size() > 2000)
            text = text.left(2000);

        QJsonObject out = makeMessage(Protocol::Type::Message);
        out.insert(QStringLiteral("sender"), session->name());
        out.insert(QStringLiteral("text"), text);
        out.insert(QStringLiteral("time"), nowString());
        postLog(QStringLiteral("RX"),
                QStringLiteral("收到 %1 的群聊消息：%2").arg(session->name(), text));
        broadcast(out);
    } else if (type == Protocol::Type::Private) {
        const QString target = obj.value(QStringLiteral("target")).toString();
        QString text = obj.value(QStringLiteral("text")).toString();
        if (text.trimmed().isEmpty())
            return;
        if (text.size() > 2000)
            text = text.left(2000);

        if (target == session->name()) {
            QJsonObject warn = makeMessage(Protocol::Type::System);
            warn.insert(QStringLiteral("text"), QStringLiteral("不能给自己发送私聊消息"));
            warn.insert(QStringLiteral("level"), QStringLiteral("warn"));
            sendTo(session, warn);
            return;
        }

        ClientSession *dst = nullptr;
        {
            QMutexLocker locker(&m_mutex);
            dst = m_users.value(target, nullptr);
        }
        if (!dst) {
            QJsonObject warn = makeMessage(Protocol::Type::System);
            warn.insert(QStringLiteral("text"), QStringLiteral("用户“%1”不在线，私聊发送失败").arg(target));
            warn.insert(QStringLiteral("level"), QStringLiteral("warn"));
            sendTo(session, warn);
            postLog(QStringLiteral("WARN"),
                    QStringLiteral("私聊失败：%1 不在线").arg(target));
            return;
        }

        QJsonObject out = makeMessage(Protocol::Type::Private);
        out.insert(QStringLiteral("sender"), session->name());
        out.insert(QStringLiteral("target"), target);
        out.insert(QStringLiteral("text"), text);
        out.insert(QStringLiteral("time"), nowString());
        sendTo(dst, out);

        QJsonObject ack = out;
        ack.insert(QStringLiteral("type"), Protocol::Type::PrivateAck);
        sendTo(session, ack);

        postLog(QStringLiteral("OK"),
                QStringLiteral("私聊转发：%1 → %2：%3")
                .arg(session->name(), target, text));
    } else if (type == Protocol::Type::Logout) {
        postLog(QStringLiteral("INFO"),
                QStringLiteral("用户 %1 主动退出聊天室").arg(session->name()));
        session->requestStop();
    }
}

void ChatServer::removeSession(ClientSession *session)
{
    QString name;
    bool wasLoggedIn = false;
    {
        QMutexLocker locker(&m_mutex);
        wasLoggedIn = session->isLoggedIn();
        if (wasLoggedIn) {
            name = session->name();
            m_users.remove(name);
        }
        m_sessions.remove(session);
    }

    if (wasLoggedIn) {
        postLog(QStringLiteral("WARN"),
                QStringLiteral("用户 %1 断开连接（%2），当前在线 %3 人")
                .arg(name, session->peer()).arg(onlineCount()));

        QJsonObject leave = makeMessage(Protocol::Type::System);
        leave.insert(QStringLiteral("text"), QStringLiteral("%1 离开了聊天室").arg(name));
        leave.insert(QStringLiteral("level"), QStringLiteral("leave"));
        broadcast(leave);
        broadcastUserList();
        emit onlineCountChanged(onlineCount());
    } else {
        postLog(QStringLiteral("INFO"), QStringLiteral("一个未登录的连接已断开"));
    }
}

void ChatServer::postLog(const QString &level, const QString &text)
{
    emit logLine(level, text);
}

QString ChatServer::nowString()
{
    return QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
}
