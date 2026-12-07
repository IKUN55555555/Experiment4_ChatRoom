#include "chatclient.h"

#include <QTcpSocket>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

ChatClient::ChatClient(QObject *parent)
    : QObject(parent)
    , m_socket(nullptr)
    , m_loginTimer(new QTimer(this))
    , m_pendingLogin(false)
    , m_loggedIn(false)
    , m_intentionalClose(false)
{
    m_loginTimer->setSingleShot(true);
    connect(m_loginTimer, &QTimer::timeout, this, &ChatClient::onLoginTimeout);
}

ChatClient::~ChatClient()
{
}

void ChatClient::ensureSocket()
{
    if (m_socket)
        return;

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClient::onDisconnected);
    connect(m_socket,
            static_cast<void (QAbstractSocket::*)(QAbstractSocket::SocketError)>(&QAbstractSocket::error),
            this, &ChatClient::onSocketError);
}

void ChatClient::connectToServer(const QString &host, quint16 port, const QString &nickname)
{
    ensureSocket();

    m_name = nickname;
    m_buffer.clear();
    m_loggedIn = false;
    m_pendingLogin = true;
    m_intentionalClose = false;

    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();

    m_socket->connectToHost(host, port);
    m_loginTimer->start(5000);   // 5 秒内未完成登录视为连接失败
}

void ChatClient::disconnectFromServer()
{
    m_intentionalClose = true;
    m_loggedIn = false;
    m_pendingLogin = false;
    m_loginTimer->stop();

    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->abort();
    }
}

void ChatClient::onConnected()
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), Protocol::Type::Login);
    obj.insert(QStringLiteral("username"), m_name);
    m_socket->write(Protocol::encode(obj));
    m_socket->flush();
}

void ChatClient::onReadyRead()
{
    m_buffer.append(m_socket->readAll());

    while (true) {
        QJsonObject obj;
        int consumed = 0;
        const Protocol::FrameReader::Result r = m_reader.next(m_buffer, &obj, &consumed);
        if (r == Protocol::FrameReader::NeedMore)
            break;
        if (r == Protocol::FrameReader::Error) {
            emit systemMessage(QStringLiteral("收到无法解析的数据，连接已断开"), QStringLiteral("error"));
            m_socket->abort();
            break;
        }
        m_buffer.remove(0, consumed);
        dispatch(obj);
    }
}

void ChatClient::dispatch(const QJsonObject &obj)
{
    const QString type = obj.value(QStringLiteral("type")).toString();

    if (type == Protocol::Type::LoginOk) {
        m_pendingLogin = false;
        m_loggedIn = true;
        m_loginTimer->stop();
        emit loginSucceeded(obj.value(QStringLiteral("username")).toString());
    } else if (type == Protocol::Type::LoginFail) {
        m_pendingLogin = false;
        m_loginTimer->stop();
        emit loginFailed(obj.value(QStringLiteral("reason")).toString());
    } else if (type == Protocol::Type::System) {
        emit systemMessage(obj.value(QStringLiteral("text")).toString(),
                           obj.value(QStringLiteral("level")).toString());
    } else if (type == Protocol::Type::UserList) {
        QStringList users;
        const QJsonArray arr = obj.value(QStringLiteral("users")).toArray();
        for (int i = 0; i < arr.size(); ++i)
            users << arr.at(i).toString();
        emit userListChanged(users);
    } else if (type == Protocol::Type::Message) {
        emit groupMessage(obj.value(QStringLiteral("sender")).toString(),
                          obj.value(QStringLiteral("text")).toString(),
                          obj.value(QStringLiteral("time")).toString());
    } else if (type == Protocol::Type::Private) {
        emit privateMessage(obj.value(QStringLiteral("sender")).toString(),
                            obj.value(QStringLiteral("target")).toString(),
                            obj.value(QStringLiteral("text")).toString(),
                            obj.value(QStringLiteral("time")).toString(),
                            true);
    } else if (type == Protocol::Type::PrivateAck) {
        emit privateMessage(obj.value(QStringLiteral("sender")).toString(),
                            obj.value(QStringLiteral("target")).toString(),
                            obj.value(QStringLiteral("text")).toString(),
                            obj.value(QStringLiteral("time")).toString(),
                            false);
    }
}

void ChatClient::onDisconnected()
{
    const bool wasLoggedIn = m_loggedIn;
    const bool wasPending = m_pendingLogin;
    m_loggedIn = false;
    m_pendingLogin = false;
    m_loginTimer->stop();

    if (m_intentionalClose) {
        m_intentionalClose = false;
        return;
    }
    if (wasLoggedIn)
        emit connectionLost();
    else if (wasPending)
        emit connectionFailed(QStringLiteral("与服务器的连接已断开"));
}

void ChatClient::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    if (m_intentionalClose)
        return;
    m_loginTimer->stop();

    if (m_pendingLogin) {
        m_pendingLogin = false;
        const QString reason = m_socket->errorString();
        m_socket->abort();
        emit connectionFailed(reason);
    }
}

void ChatClient::onLoginTimeout()
{
    if (!m_pendingLogin)
        return;
    m_pendingLogin = false;
    if (m_socket)
        m_socket->abort();
    emit connectionFailed(QStringLiteral("连接服务器超时，请检查 IP 地址和端口"));
}

void ChatClient::sendGroupMessage(const QString &text)
{
    if (!m_loggedIn || !m_socket)
        return;

    QJsonObject obj;
    obj.insert(QStringLiteral("type"), Protocol::Type::Message);
    obj.insert(QStringLiteral("text"), text);
    m_socket->write(Protocol::encode(obj));
    m_socket->flush();
}

void ChatClient::sendPrivateMessage(const QString &target, const QString &text)
{
    if (!m_loggedIn || !m_socket)
        return;

    QJsonObject obj;
    obj.insert(QStringLiteral("type"), Protocol::Type::Private);
    obj.insert(QStringLiteral("target"), target);
    obj.insert(QStringLiteral("text"), text);
    m_socket->write(Protocol::encode(obj));
    m_socket->flush();
}
