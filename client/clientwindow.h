#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>
#include <QStringList>

class ChatClient;
class QStackedWidget;
class QLineEdit;
class QSpinBox;
class QPushButton;
class QLabel;
class QTextBrowser;
class QListWidget;
class QListWidgetItem;
class QFrame;

class ClientWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow() override;

    void autoLogin(const QString &host, quint16 port, const QString &nickname);

private slots:
    void doLogin();
    void onLoginSucceeded(const QString &nickname);
    void onLoginFailed(const QString &reason);
    void onConnectionFailed(const QString &reason);
    void onConnectionLost();
    void onSystemMessage(const QString &text, const QString &level);
    void onGroupMessage(const QString &sender, const QString &text, const QString &time);
    void onPrivateMessage(const QString &sender, const QString &target,
                          const QString &text, const QString &time, bool incoming);
    void onUserListChanged(const QStringList &users);
    void sendCurrentText();
    void onUserDoubleClicked(QListWidgetItem *item);
    void clearPrivateTarget();
    void logout();

private:
    void buildUi();
    QWidget *buildLoginPage();
    QWidget *buildChatPage();
    void appendHtml(const QString &html);
    void appendHtml(const QString &html, Qt::Alignment alignment);
    void setLoginStatus(const QString &text, bool error);
    void resetToLogin(const QString &tip, bool error);
    void updatePrivateBar();

    ChatClient *m_client;
    QStackedWidget *m_stack;
    QLabel *m_titleLabel;
    QLabel *m_connPill;

    // 登录页
    QLineEdit *m_nameEdit;
    QLineEdit *m_hostEdit;
    QSpinBox *m_portSpin;
    QPushButton *m_loginBtn;
    QLabel *m_loginStatus;

    // 聊天页
    QTextBrowser *m_chatView;
    QListWidget *m_userList;
    QLabel *m_userCountLabel;
    QLineEdit *m_input;
    QPushButton *m_sendBtn;
    QFrame *m_privateBar;
    QLabel *m_privateLabel;
    QFrame *m_banner;
    QLabel *m_bannerText;
    QPushButton *m_reloginBtn;

    QString m_nickname;
    QString m_privateTarget;
};

#endif // CLIENTWINDOW_H
