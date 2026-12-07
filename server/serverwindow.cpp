#include "serverwindow.h"
#include "chatserver.h"
#include "../common/style.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>
#include <QTextEdit>
#include <QListWidget>
#include <QTimer>
#include <QTime>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QScrollBar>
#include <QStyle>

namespace {

QString localAddressText()
{
    QStringList ips;
    const QList<QHostAddress> all = QNetworkInterface::allAddresses();
    for (int i = 0; i < all.size(); ++i) {
        const QHostAddress &a = all.at(i);
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback()) {
            ips << a.toString();
            if (ips.size() >= 2)
                break;
        }
    }
    if (ips.isEmpty())
        return QStringLiteral("127.0.0.1");
    return ips.join(QStringLiteral("  /  "));
}

QString levelColor(const QString &level)
{
    if (level == QLatin1String("OK"))   return QStringLiteral("#34d399");
    if (level == QLatin1String("WARN")) return QStringLiteral("#fbbf24");
    if (level == QLatin1String("ERR"))  return QStringLiteral("#f87171");
    if (level == QLatin1String("RX"))   return QStringLiteral("#60a5fa");
    if (level == QLatin1String("TX"))   return QStringLiteral("#c084fc");
    if (level == QLatin1String("BC"))   return QStringLiteral("#2dd4bf");
    return QStringLiteral("#94a3b8");
}

} // namespace

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_server(new ChatServer(this))
{
    setWindowTitle(QStringLiteral("多线程聊天室 · 服务器"));
    resize(960, 660);
    setStyleSheet(chatStyleSheet());
    buildUi();

    connect(m_server, &ChatServer::logLine, this, &ServerWindow::onLogLine);
    connect(m_server, &ChatServer::userListChanged, this, &ServerWindow::onUserListChanged);
    connect(m_server, &ChatServer::stateChanged, this, &ServerWindow::onStateChanged);

    m_statTimer = new QTimer(this);
    connect(m_statTimer, &QTimer::timeout, this, &ServerWindow::refreshStats);
    m_statTimer->start(500);

    onLogLine(QStringLiteral("INFO"), QStringLiteral("服务器控制台就绪，请点击“启动服务器”开始监听"));
    onUserListChanged(QStringList());
}

ServerWindow::~ServerWindow()
{
}

void ServerWindow::buildUi()
{
    QWidget *root = new QWidget(this);
    root->setObjectName(QStringLiteral("Root"));
    setCentralWidget(root);

    QVBoxLayout *main = new QVBoxLayout(root);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);

    // ---------- 顶部标题栏 ----------
    QFrame *header = new QFrame(root);
    header->setObjectName(QStringLiteral("Header"));
    header->setFixedHeight(78);

    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(24, 12, 24, 12);
    hl->setSpacing(12);

    QVBoxLayout *titles = new QVBoxLayout;
    titles->setSpacing(3);
    QLabel *title = new QLabel(QStringLiteral("多线程聊天室 · 服务器"), header);
    title->setObjectName(QStringLiteral("HeaderTitle"));
    QLabel *sub = new QLabel(QStringLiteral("QTcpServer + QThreadPool  |  每连接一线程  |  JSON 长度前缀协议"), header);
    sub->setObjectName(QStringLiteral("HeaderSub"));
    titles->addWidget(title);
    titles->addWidget(sub);

    QLabel *badge = new QLabel(QStringLiteral("本机 %1").arg(localAddressText()), header);
    badge->setObjectName(QStringLiteral("HeaderBadge"));

    hl->addLayout(titles);
    hl->addStretch();
    hl->addWidget(badge);
    main->addWidget(header);

    // ---------- 主体 ----------
    QWidget *body = new QWidget(root);
    body->setObjectName(QStringLiteral("Root"));
    QVBoxLayout *bl = new QVBoxLayout(body);
    bl->setContentsMargins(18, 16, 18, 16);
    bl->setSpacing(12);

    // 控制卡片
    QFrame *ctrl = new QFrame(body);
    ctrl->setObjectName(QStringLiteral("Card"));
    ctrl->setFixedHeight(74);
    QHBoxLayout *cl = new QHBoxLayout(ctrl);
    cl->setContentsMargins(18, 12, 18, 12);
    cl->setSpacing(10);

    QLabel *portLabel = new QLabel(QStringLiteral("监听端口"), ctrl);
    portLabel->setObjectName(QStringLiteral("FieldLabel"));
    m_portSpin = new QSpinBox(ctrl);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(96);

    m_toggleBtn = new QPushButton(QStringLiteral("启动服务器"), ctrl);
    m_toggleBtn->setObjectName(QStringLiteral("Primary"));
    m_toggleBtn->setFixedWidth(124);
    m_toggleBtn->setCursor(Qt::PointingHandCursor);

    m_statePill = new QLabel(QStringLiteral("已停止"), ctrl);
    m_statePill->setObjectName(QStringLiteral("PillOff"));
    m_statePill->setAlignment(Qt::AlignCenter);

    m_statLabel = new QLabel(QStringLiteral("在线 0 人  ·  工作线程 0/16"), ctrl);
    m_statLabel->setObjectName(QStringLiteral("Muted"));

    cl->addWidget(portLabel);
    cl->addWidget(m_portSpin);
    cl->addSpacing(4);
    cl->addWidget(m_toggleBtn);
    cl->addSpacing(6);
    cl->addWidget(m_statePill);
    cl->addStretch();
    cl->addWidget(m_statLabel);
    bl->addWidget(ctrl);

    // 日志 + 用户列表
    QHBoxLayout *content = new QHBoxLayout;
    content->setSpacing(12);

    QFrame *logCard = new QFrame(body);
    logCard->setObjectName(QStringLiteral("Card"));
    QVBoxLayout *ll = new QVBoxLayout(logCard);
    ll->setContentsMargins(14, 12, 14, 12);
    ll->setSpacing(8);

    QHBoxLayout *logHeader = new QHBoxLayout;
    logHeader->setSpacing(10);
    QLabel *logTitle = new QLabel(QStringLiteral("服务器日志"), logCard);
    logTitle->setObjectName(QStringLiteral("SectionTitle"));
    QLabel *legend = new QLabel(QStringLiteral("RX 收包 · TX 发包 · BC 广播 · WARN 事件"), logCard);
    legend->setObjectName(QStringLiteral("Muted"));
    QPushButton *clearBtn = new QPushButton(QStringLiteral("清空"), logCard);
    clearBtn->setObjectName(QStringLiteral("Ghost"));
    clearBtn->setFixedWidth(60);
    clearBtn->setCursor(Qt::PointingHandCursor);

    logHeader->addWidget(logTitle);
    logHeader->addWidget(legend);
    logHeader->addStretch();
    logHeader->addWidget(clearBtn);
    ll->addLayout(logHeader);

    m_logView = new QTextEdit(logCard);
    m_logView->setObjectName(QStringLiteral("Log"));
    m_logView->setReadOnly(true);
    m_logView->setLineWrapMode(QTextEdit::WidgetWidth);
    ll->addWidget(m_logView, 1);
    content->addWidget(logCard, 1);

    QFrame *userCard = new QFrame(body);
    userCard->setObjectName(QStringLiteral("Card"));
    userCard->setFixedWidth(230);
    QVBoxLayout *ul = new QVBoxLayout(userCard);
    ul->setContentsMargins(14, 12, 14, 12);
    ul->setSpacing(8);

    QHBoxLayout *userHeader = new QHBoxLayout;
    QLabel *userTitle = new QLabel(QStringLiteral("在线用户"), userCard);
    userTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_userCountLabel = new QLabel(QStringLiteral("0 人"), userCard);
    m_userCountLabel->setObjectName(QStringLiteral("Muted"));
    userHeader->addWidget(userTitle);
    userHeader->addStretch();
    userHeader->addWidget(m_userCountLabel);
    ul->addLayout(userHeader);

    m_userList = new QListWidget(userCard);
    m_userList->setSelectionMode(QAbstractItemView::NoSelection);
    m_userList->setFocusPolicy(Qt::NoFocus);
    ul->addWidget(m_userList, 1);

    QLabel *tip = new QLabel(QStringLiteral("用户表由服务器统一维护，\n加入 / 退出后立即同步给所有客户端。"), userCard);
    tip->setObjectName(QStringLiteral("Muted"));
    tip->setWordWrap(true);
    ul->addWidget(tip);
    content->addWidget(userCard);

    bl->addLayout(content, 1);
    main->addWidget(body, 1);

    connect(m_toggleBtn, &QPushButton::clicked, this, &ServerWindow::toggleServer);
    connect(clearBtn, &QPushButton::clicked, this, &ServerWindow::clearLog);
}

void ServerWindow::toggleServer()
{
    if (!m_server->isRunning()) {
        QString err;
        if (!m_server->startServer(quint16(m_portSpin->value()), &err)) {
            m_statePill->setText(QStringLiteral("启动失败"));
            m_statePill->setObjectName(QStringLiteral("PillLost"));
            m_statePill->style()->unpolish(m_statePill);
            m_statePill->style()->polish(m_statePill);
        }
    } else {
        m_toggleBtn->setEnabled(false);
        m_server->stopServer();
        m_toggleBtn->setEnabled(true);
    }
}

void ServerWindow::onStateChanged(bool running)
{
    setRunningState(running);
}

void ServerWindow::setRunningState(bool running)
{
    m_portSpin->setEnabled(!running);
    m_toggleBtn->setText(running ? QStringLiteral("停止服务器") : QStringLiteral("启动服务器"));
    m_toggleBtn->setObjectName(running ? QStringLiteral("Danger") : QStringLiteral("Primary"));
    m_toggleBtn->style()->unpolish(m_toggleBtn);
    m_toggleBtn->style()->polish(m_toggleBtn);

    m_statePill->setObjectName(running ? QStringLiteral("PillOn") : QStringLiteral("PillOff"));
    m_statePill->setText(running ? QStringLiteral("运行中 · 端口 %1").arg(m_portSpin->value())
                                 : QStringLiteral("已停止"));
    m_statePill->style()->unpolish(m_statePill);
    m_statePill->style()->polish(m_statePill);
    m_statePill->adjustSize();
    refreshStats();
}

void ServerWindow::refreshStats()
{
    m_statLabel->setText(QStringLiteral("在线 %1 人  ·  工作线程 %2/%3")
                         .arg(m_server->onlineCount())
                         .arg(m_server->activeThreadCount())
                         .arg(m_server->maxThreadCount()));
}

void ServerWindow::onLogLine(const QString &level, const QString &text)
{
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    const QString html = QStringLiteral(
                "<span style='color:#64748b;'>%1</span> "
                "<span style='color:%2;'>[%3]</span> "
                "<span style='color:#e2e8f0;'>%4</span>")
            .arg(time, levelColor(level), level, text.toHtmlEscaped());
    m_logView->append(html);
    QScrollBar *bar = m_logView->verticalScrollBar();
    bar->setValue(bar->maximum());
}

void ServerWindow::onUserListChanged(const QStringList &users)
{
    m_userList->clear();
    for (int i = 0; i < users.size(); ++i) {
        QListWidgetItem *item = new QListWidgetItem(QStringLiteral("●  %1").arg(users.at(i)), m_userList);
        item->setForeground(QColor(QStringLiteral("#0f766e")));
    }
    m_userCountLabel->setText(QStringLiteral("%1 人").arg(users.size()));
}

void ServerWindow::clearLog()
{
    m_logView->clear();
    onLogLine(QStringLiteral("INFO"), QStringLiteral("日志已清空"));
}
