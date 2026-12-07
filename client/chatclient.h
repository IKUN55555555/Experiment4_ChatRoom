#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QAbstractSocket>
#include "../common/protocol.h"

class QTcpSocket;
class QTimer;

// 客户端网络层：非阻塞 socket 全部运行在 GUI 线程，
// readyRead 里只做解析和发信号，界面刷新交给主线程，避免收发消息时卡顿。
class ChatClient : public QObject
{
    Q_OBJECT
public:
    explicit ChatClient(QObject *parent = nullptr);
    ~ChatClient() override;

    void connectToServer(const QString &host, quint16 port, const QString &nickname);
    void disconnectFromServer();
    void sendGroupMessage(const QString &text);
    void sendPrivateMessage(const QString &target, const QString &text);

    bool isLoggedIn() const { return m_loggedIn; }
    QString nickname() const { return m_name; }

signals:
    void loginSucceeded(const QString &nickname);
    void loginFailed(const QString &reason);
    void connectionFailed(const QString &reason);
    void connectionLost();
    void systemMessage(const QString &text, const QString &level);
    void groupMessage(const QString &sender, const QString &text, const QString &time);
    void privateMessage(const QString &sender, const QString &target,
                        const QString &text, const QString &time, bool incoming);
    void userListChanged(const QStringList &users);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onLoginTimeout();

private:
    void ensureSocket();
    void dispatch(const QJsonObject &obj);

    QTcpSocket *m_socket;
    QTimer *m_loginTimer;
    Protocol::FrameReader m_reader;
    QByteArray m_buffer;
    QString m_name;
    bool m_pendingLogin;
    bool m_loggedIn;
    bool m_intentionalClose;
};

#endif // CHATCLIENT_H
