#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QTcpServer>
#include <QThreadPool>
#include <QMutex>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QJsonObject>
#include <QAtomicInt>

class ClientSession;

// 服务器核心：
// QTcpServer 只在主线程接收连接，incomingConnection() 把描述符交给 QThreadPool，
// 每个连接由 ClientSession 在工作线程中独立读写；共享的用户表用 QMutex 保护。
class ChatServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool startServer(quint16 port, QString *errorString = nullptr);
    void stopServer();

    bool isRunning() const;
    quint16 listeningPort() const;
    int onlineCount() const;
    int activeThreadCount() const;
    int maxThreadCount() const;

    // 由工作线程调用（内部加锁）
    void processFrame(ClientSession *session, const QJsonObject &obj);
    void removeSession(ClientSession *session);
    void postLog(const QString &level, const QString &text);

signals:
    void logLine(const QString &level, const QString &text);
    void userListChanged(const QStringList &users);
    void onlineCountChanged(int count);
    void stateChanged(bool running);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private:
    bool registerUser(ClientSession *session, const QString &name, QString *error);
    void rejectLogin(ClientSession *session, const QString &reason);
    void broadcast(const QJsonObject &obj);
    void broadcastUserList();
    void sendTo(ClientSession *session, const QJsonObject &obj);
    QStringList userList() const;
    static QString nowString();

    QThreadPool m_pool;
    mutable QMutex m_mutex;                 // 保护 m_sessions / m_users
    QSet<ClientSession *> m_sessions;
    QHash<QString, ClientSession *> m_users;
    QAtomicInt m_stopping;
};

#endif // CHATSERVER_H
