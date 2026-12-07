#ifndef CLIENTSESSION_H
#define CLIENTSESSION_H

#include <QRunnable>
#include <QMutex>
#include <QList>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QAtomicInt>

class ChatServer;

// 一个客户端连接对应一个 ClientSession，由 QThreadPool 的工作线程执行。
// 线程归属：QTcpSocket 在 run() 内部创建，只在本线程读写；
// 跨线程只通过 enqueue() 投递待发帧（QMutex 保护），保证线程安全。
class ClientSession : public QRunnable
{
public:
    explicit ClientSession(qintptr socketDescriptor, ChatServer *server);
    ~ClientSession() override;

    void run() override;

    void enqueue(const QByteArray &frame);
    void requestStop() { m_stop.storeRelease(1); }

    void sendJson(const QJsonObject &obj);

    QString name() const;
    QString displayName() const;
    QString peer() const;
    bool isLoggedIn() const;
    void markLoggedIn(const QString &name);

private:
    qintptr m_fd;
    ChatServer *m_server;

    mutable QMutex m_mutex;       // 保护 m_name / m_outbox / m_peer
    QList<QByteArray> m_outbox;   // 主线程投递、工作线程发送
    QString m_name;
    QString m_peer;
    bool m_loggedIn;
    QAtomicInt m_stop;
};

#endif // CLIENTSESSION_H
