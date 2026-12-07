#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QMainWindow>
#include <QStringList>

class ChatServer;
class QSpinBox;
class QPushButton;
class QLabel;
class QTextEdit;
class QListWidget;
class QTimer;

class ServerWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

private slots:
    void toggleServer();
    void onLogLine(const QString &level, const QString &text);
    void onUserListChanged(const QStringList &users);
    void onStateChanged(bool running);
    void refreshStats();
    void clearLog();

private:
    void buildUi();
    void setRunningState(bool running);

    ChatServer *m_server;
    QSpinBox *m_portSpin;
    QPushButton *m_toggleBtn;
    QLabel *m_statePill;
    QLabel *m_statLabel;
    QLabel *m_userCountLabel;
    QTextEdit *m_logView;
    QListWidget *m_userList;
    QTimer *m_statTimer;
};

#endif // SERVERWINDOW_H
