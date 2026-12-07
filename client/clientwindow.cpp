#include "clientwindow.h"
#include "chatclient.h"
#include "../common/style.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QListWidget>
#include <QStackedWidget>
#include <QScrollBar>
#include <QStyle>
#include <QTime>
#include <QHash>
#include <QTextCursor>
#include <QTextBlockFormat>
#include <QTextCharFormat>

namespace {

QString colorForName(const QString &name)
{
    static const char *colors[] = { "#2563eb", "#7c3aed", "#c2410c", "#0f766e", "#be123c", "#4338ca" };
    return QString::fromLatin1(colors[qHash(name) % 6]);
}

QString friendlyError(const QString &raw)
{
    if (raw.contains(QStringLiteral("refused"), Qt::CaseInsensitive))
        return QStringLiteral("无法连接服务器：Connection refused，请先启动服务器并确认端口一致");
    if (raw.contains(QStringLiteral("Host not found"), Qt::CaseInsensitive)
            || raw.contains(QStringLiteral("not found"), Qt::CaseInsensitive))
        return QStringLiteral("无法解析服务器地址，请检查 IP 是否正确");
    return QStringLiteral("连接失败：%1").arg(raw);
}

} // namespace

ClientWindow::ClientWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_client(new ChatClient(this))
{
    setWindowTitle(QStringLiteral("多线程聊天室 · 客户端"));
    resize(900, 640);
    setStyleSheet(chatStyleSheet());
    buildUi();

    connect(m_client, &ChatClient::loginSucceeded, this, &ClientWindow::onLoginSucceeded);
    connect(m_client, &ChatClient::loginFailed, this, &ClientWindow::onLoginFailed);
    connect(m_client, &ChatClient::connectionFailed, this, &ClientWindow::onConnectionFailed);
    connect(m_client, &ChatClient::connectionLost, this, &ClientWindow::onConnectionLost);
    connect(m_client, &ChatClient::systemMessage, this, &ClientWindow::onSystemMessage);
    connect(m_client, &ChatClient::groupMessage, this, &ClientWindow::onGroupMessage);
    connect(m_client, &ChatClient::privateMessage, this, &ClientWindow::onPrivateMessage);
    connect(m_client, &ChatClient::userListChanged, this, &ClientWindow::onUserListChanged);
}

ClientWindow::~ClientWindow()
{
}

void ClientWindow::buildUi()
{
    QWidget *root = new QWidget(this);
    root->setObjectName(QStringLiteral("Root"));
    setCentralWidget(root);

    QVBoxLayout *main = new QVBoxLayout(root);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);

    QFrame *header = new QFrame(root);
    header->setObjectName(QStringLiteral("Header"));
    header->setFixedHeight(82);

    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(24, 12, 24, 12);
    hl->setSpacing(12);

    QVBoxLayout *titles = new QVBoxLayout;
    titles->setSpacing(3);
    m_titleLabel = new QLabel(QStringLiteral("多线程聊天室"), header);
    m_titleLabel->setObjectName(QStringLiteral("HeaderTitle"));
    QLabel *sub = new QLabel(QStringLiteral("客户端  ·  群聊广播 / 点对点私聊 / 在线成员实时同步"), header);
    sub->setObjectName(QStringLiteral("HeaderSub"));
    titles->addWidget(m_titleLabel);
    titles->addWidget(sub);

    QLabel *badge = new QLabel(QStringLiteral("实验四 · 多线程程序设计"), header);
    badge->setObjectName(QStringLiteral("HeaderBadge"));

    m_connPill = new QLabel(QStringLiteral("未连接"), header);
    m_connPill->setObjectName(QStringLiteral("PillOff"));
    m_connPill->setAlignment(Qt::AlignCenter);

    hl->addLayout(titles);
    hl->addStretch();
    hl->addWidget(badge);
    hl->addWidget(m_connPill);
    main->addWidget(header);

    m_stack = new QStackedWidget(root);
    m_stack->addWidget(buildLoginPage());
    m_stack->addWidget(buildChatPage());
    m_stack->setCurrentIndex(0);
    main->addWidget(m_stack, 1);
}

QWidget *ClientWindow::buildLoginPage()
{
    QWidget *page = new QWidget;
    page->setObjectName(QStringLiteral("Root"));

    QVBoxLayout *vl = new QVBoxLayout(page);
    vl->setContentsMargins(24, 24, 24, 24);
    vl->setSpacing(0);
    vl->addStretch();

    QHBoxLayout *row = new QHBoxLayout;
    row->addStretch();

    QFrame *card = new QFrame(page);
    card->setObjectName(QStringLiteral("Card"));
    card->setFixedWidth(430);

    QVBoxLayout *cl = new QVBoxLayout(card);
    cl->setContentsMargins(30, 26, 30, 26);
    cl->setSpacing(8);

    QLabel *title = new QLabel(QStringLiteral("登录聊天室"), card);
    title->setObjectName(QStringLiteral("SectionTitle"));
    QLabel *tip = new QLabel(QStringLiteral("输入昵称并连接服务器，同一台电脑可同时运行多个客户端。"), card);
    tip->setObjectName(QStringLiteral("Muted"));
    tip->setWordWrap(true);

    QLabel *nameLabel = new QLabel(QStringLiteral("昵称"), card);
    nameLabel->setObjectName(QStringLiteral("FieldLabel"));
    m_nameEdit = new QLineEdit(card);
    m_nameEdit->setPlaceholderText(QStringLiteral("例如：张三"));
    m_nameEdit->setMaxLength(16);

    QLabel *addrLabel = new QLabel(QStringLiteral("服务器地址"), card);
    addrLabel->setObjectName(QStringLiteral("FieldLabel"));
    QHBoxLayout *addrRow = new QHBoxLayout;
    addrRow->setSpacing(8);
    m_hostEdit = new QLineEdit(card);
    m_hostEdit->setText(QStringLiteral("127.0.0.1"));
    m_hostEdit->setPlaceholderText(QStringLiteral("IP 地址"));
    m_portSpin = new QSpinBox(card);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(92);
    addrRow->addWidget(m_hostEdit, 1);
    addrRow->addWidget(m_portSpin);

    m_loginBtn = new QPushButton(QStringLiteral("进入聊天室"), card);
    m_loginBtn->setObjectName(QStringLiteral("Primary"));
    m_loginBtn->setMinimumHeight(40);
    m_loginBtn->setCursor(Qt::PointingHandCursor);

    m_loginStatus = new QLabel(card);
    m_loginStatus->setWordWrap(true);
    m_loginStatus->setMinimumHeight(20);
    m_loginStatus->setVisible(false);

    cl->addWidget(title);
    cl->addWidget(tip);
    cl->addSpacing(14);
    cl->addWidget(nameLabel);
    cl->addWidget(m_nameEdit);
    cl->addSpacing(4);
    cl->addWidget(addrLabel);
    cl->addLayout(addrRow);
    cl->addSpacing(14);
    cl->addWidget(m_loginBtn);
    cl->addWidget(m_loginStatus);

    row->addWidget(card, 0, Qt::AlignHCenter);
    row->addStretch();
    vl->addLayout(row);
    vl->addSpacing(18);

    QLabel *hint = new QLabel(QStringLiteral("提示：服务器未启动时连接会失败；启动 ChatServer 后点击“进入聊天室”。"), page);
    hint->setObjectName(QStringLiteral("Muted"));
    hint->setAlignment(Qt::AlignHCenter);
    vl->addWidget(hint);
    vl->addStretch();

    connect(m_loginBtn, &QPushButton::clicked, this, &ClientWindow::doLogin);
    connect(m_nameEdit, &QLineEdit::returnPressed, this, &ClientWindow::doLogin);
    connect(m_hostEdit, &QLineEdit::returnPressed, this, &ClientWindow::doLogin);

    return page;
}

QWidget *ClientWindow::buildChatPage()
{
    QWidget *page = new QWidget;
    page->setObjectName(QStringLiteral("Root"));

    QVBoxLayout *vl = new QVBoxLayout(page);
    vl->setContentsMargins(14, 12, 14, 12);
    vl->setSpacing(10);

    // 断线提示条
    m_banner = new QFrame(page);
    m_banner->setObjectName(QStringLiteral("Banner"));
    m_banner->setVisible(false);
    QHBoxLayout *bannerLayout = new QHBoxLayout(m_banner);
    bannerLayout->setContentsMargins(12, 7, 8, 7);
    bannerLayout->setSpacing(8);
    m_bannerText = new QLabel(QStringLiteral("与服务器的连接已断开"), m_banner);
    m_bannerText->setObjectName(QStringLiteral("BannerText"));
    m_reloginBtn = new QPushButton(QStringLiteral("重新登录"), m_banner);
    m_reloginBtn->setObjectName(QStringLiteral("Ghost"));
    m_reloginBtn->setFixedHeight(26);
    m_reloginBtn->setCursor(Qt::PointingHandCursor);
    bannerLayout->addWidget(m_bannerText);
    bannerLayout->addStretch();
    bannerLayout->addWidget(m_reloginBtn);
    vl->addWidget(m_banner);

    QHBoxLayout *body = new QHBoxLayout;
    body->setSpacing(10);

    m_chatView = new QTextBrowser(page);
    m_chatView->setObjectName(QStringLiteral("Chat"));
    m_chatView->setOpenLinks(false);
    body->addWidget(m_chatView, 1);

    QWidget *right = new QWidget(page);
    right->setFixedWidth(214);
    QVBoxLayout *rl = new QVBoxLayout(right);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(6);

    QHBoxLayout *userHeader = new QHBoxLayout;
    QLabel *userTitle = new QLabel(QStringLiteral("在线成员"), right);
    userTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_userCountLabel = new QLabel(QStringLiteral("0"), right);
    m_userCountLabel->setObjectName(QStringLiteral("Muted"));
    userHeader->addWidget(userTitle);
    userHeader->addStretch();
    userHeader->addWidget(m_userCountLabel);
    rl->addLayout(userHeader);

    m_userList = new QListWidget(right);
    m_userList->setFocusPolicy(Qt::NoFocus);
    rl->addWidget(m_userList, 1);

    QLabel *tip = new QLabel(QStringLiteral("双击成员可发送私聊"), right);
    tip->setObjectName(QStringLiteral("Muted"));
    rl->addWidget(tip);

    body->addWidget(right);
    vl->addLayout(body, 1);

    // 私聊提示条
    m_privateBar = new QFrame(page);
    m_privateBar->setObjectName(QStringLiteral("Banner"));
    m_privateBar->setStyleSheet(QStringLiteral(
        "QFrame#Banner { background: #fff7ed; border: 1px solid #fed7aa; border-radius: 6px; }"));
    m_privateBar->setVisible(false);
    QHBoxLayout *pb = new QHBoxLayout(m_privateBar);
    pb->setContentsMargins(10, 4, 6, 4);
    pb->setSpacing(6);
    m_privateLabel = new QLabel(m_privateBar);
    m_privateLabel->setStyleSheet(QStringLiteral("color:#c2410c; font-size:12px; font-weight:600;"));
    QPushButton *cancelPrivate = new QPushButton(QStringLiteral("×"), m_privateBar);
    cancelPrivate->setObjectName(QStringLiteral("Mini"));
    cancelPrivate->setFixedSize(22, 22);
    cancelPrivate->setCursor(Qt::PointingHandCursor);
    pb->addWidget(m_privateLabel);
    pb->addStretch();
    pb->addWidget(cancelPrivate);
    vl->addWidget(m_privateBar);

    QHBoxLayout *inputRow = new QHBoxLayout;
    inputRow->setSpacing(8);
    m_input = new QLineEdit(page);
    m_input->setPlaceholderText(QStringLiteral("输入消息，回车发送…"));
    m_input->setMinimumHeight(40);
    m_sendBtn = new QPushButton(QStringLiteral("发送"), page);
    m_sendBtn->setObjectName(QStringLiteral("Primary"));
    m_sendBtn->setFixedSize(86, 40);
    m_sendBtn->setCursor(Qt::PointingHandCursor);
    QPushButton *exitBtn = new QPushButton(QStringLiteral("退出"), page);
    exitBtn->setObjectName(QStringLiteral("Ghost"));
    exitBtn->setFixedSize(74, 40);
    exitBtn->setCursor(Qt::PointingHandCursor);

    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_sendBtn);
    inputRow->addWidget(exitBtn);
    vl->addLayout(inputRow);

    connect(m_sendBtn, &QPushButton::clicked, this, &ClientWindow::sendCurrentText);
    connect(m_input, &QLineEdit::returnPressed, this, &ClientWindow::sendCurrentText);
    connect(exitBtn, &QPushButton::clicked, this, &ClientWindow::logout);
    connect(m_userList, &QListWidget::itemDoubleClicked, this, &ClientWindow::onUserDoubleClicked);
    connect(cancelPrivate, &QPushButton::clicked, this, &ClientWindow::clearPrivateTarget);
    connect(m_reloginBtn, &QPushButton::clicked, this, [this]() {
        resetToLogin(QStringLiteral("连接已断开，请输入昵称重新登录"), true);
    });

    return page;
}

void ClientWindow::autoLogin(const QString &host, quint16 port, const QString &nickname)
{
    m_nameEdit->setText(nickname);
    m_hostEdit->setText(host);
    m_portSpin->setValue(int(port));
    doLogin();
}

void ClientWindow::doLogin()
{
    const QString name = m_nameEdit->text().trimmed();
    const QString host = m_hostEdit->text().trimmed();

    if (name.isEmpty()) {
        setLoginStatus(QStringLiteral("请输入昵称"), true);
        m_nameEdit->setFocus();
        return;
    }
    if (host.isEmpty()) {
        setLoginStatus(QStringLiteral("请输入服务器地址"), true);
        m_hostEdit->setFocus();
        return;
    }

    m_loginBtn->setEnabled(false);
    m_loginBtn->setText(QStringLiteral("连接中…"));
    setLoginStatus(QStringLiteral("正在连接 %1:%2 …").arg(host).arg(m_portSpin->value()), false);
    m_client->connectToServer(host, quint16(m_portSpin->value()), name);
}

void ClientWindow::onLoginSucceeded(const QString &nickname)
{
    m_nickname = nickname;
    m_loginBtn->setEnabled(true);
    m_loginBtn->setText(QStringLiteral("进入聊天室"));
    setLoginStatus(QString(), false);

    m_titleLabel->setText(QStringLiteral("%1 的聊天室").arg(nickname));
    setWindowTitle(QStringLiteral("多线程聊天室 · %1").arg(nickname));
    m_connPill->setObjectName(QStringLiteral("PillOn"));
    m_connPill->setText(QStringLiteral("已连接"));
    m_connPill->style()->unpolish(m_connPill);
    m_connPill->style()->polish(m_connPill);

    m_chatView->clear();
    m_banner->setVisible(false);
    m_input->setEnabled(true);
    m_sendBtn->setEnabled(true);
    m_input->clear();
    clearPrivateTarget();
    m_stack->setCurrentIndex(1);
    m_input->setFocus();

    appendHtml(QStringLiteral("<span style='color:#94a3b8;font-size:12px;'>—— 欢迎来到聊天室，%1 ——</span>")
        .arg(nickname.toHtmlEscaped()), Qt::AlignHCenter);
}

void ClientWindow::onLoginFailed(const QString &reason)
{
    m_loginBtn->setEnabled(true);
    m_loginBtn->setText(QStringLiteral("进入聊天室"));
    setLoginStatus(reason, true);
}

void ClientWindow::onConnectionFailed(const QString &reason)
{
    m_loginBtn->setEnabled(true);
    m_loginBtn->setText(QStringLiteral("进入聊天室"));
    setLoginStatus(friendlyError(reason), true);
}

void ClientWindow::onConnectionLost()
{
    m_connPill->setObjectName(QStringLiteral("PillLost"));
    m_connPill->setText(QStringLiteral("连接已断开"));
    m_connPill->style()->unpolish(m_connPill);
    m_connPill->style()->polish(m_connPill);

    m_input->setEnabled(false);
    m_sendBtn->setEnabled(false);
    m_banner->setVisible(true);
    m_bannerText->setText(QStringLiteral("与服务器的连接已断开，消息无法发送"));
    appendHtml(QStringLiteral("<span style='color:#dc2626;font-size:12px;'>—— 与服务器的连接已断开 ——</span>"),
               Qt::AlignHCenter);
}

void ClientWindow::onSystemMessage(const QString &text, const QString &level)
{
    QString color = QStringLiteral("#94a3b8");
    if (level == QLatin1String("join"))  color = QStringLiteral("#0f766e");
    if (level == QLatin1String("leave")) color = QStringLiteral("#b45309");
    if (level == QLatin1String("warn") || level == QLatin1String("error"))
        color = QStringLiteral("#dc2626");

    appendHtml(QStringLiteral("<span style='color:%1;font-size:12px;'>—— %2 ——</span>")
               .arg(color, text.toHtmlEscaped()), Qt::AlignHCenter);
}

void ClientWindow::onGroupMessage(const QString &sender, const QString &text, const QString &time)
{
    const bool self = (sender == m_nickname);
    const QString displayName = self ? QStringLiteral("我") : sender.toHtmlEscaped();
    const QString color = self ? QStringLiteral("#0f766e") : colorForName(sender);

    appendHtml(QStringLiteral(
        "<span style='color:#94a3b8;font-size:12px;'>[%1]</span> "
        "<span style='color:%2;font-weight:600;'>%3</span>"
        "<span style='color:#64748b;'>：</span>"
        "<span style='color:#1e293b;'>%4</span>")
        .arg(time, color, displayName, text.toHtmlEscaped()));
}

void ClientWindow::onPrivateMessage(const QString &sender, const QString &target,
                                    const QString &text, const QString &time, bool incoming)
{
    const QString body = QStringLiteral(
        "<span style='color:#94a3b8;font-size:12px;'>[%1]</span> "
        "<span style='color:#c2410c;font-weight:600;'>[私聊]</span> "
        "<span style='color:#9a3412;'>%2</span>"
        "<span style='color:#64748b;'>：</span>"
        "<span style='color:#1e293b;'>%3</span>");

    if (incoming) {
        appendHtml(body.arg(time,
                            QStringLiteral("%1 → 我").arg(sender.toHtmlEscaped()),
                            text.toHtmlEscaped()));
    } else {
        appendHtml(body.arg(time,
                            QStringLiteral("我 → %1").arg(target.toHtmlEscaped()),
                            text.toHtmlEscaped()));
    }
}

void ClientWindow::onUserListChanged(const QStringList &users)
{
    m_userList->clear();
    for (int i = 0; i < users.size(); ++i) {
        const QString name = users.at(i);
        const QString label = (name == m_nickname) ? QStringLiteral("%1（我）").arg(name) : name;
        QListWidgetItem *item = new QListWidgetItem(label, m_userList);
        item->setData(Qt::UserRole, name);
    }
    m_userCountLabel->setText(QStringLiteral("%1 人").arg(users.size()));

    if (!m_privateTarget.isEmpty() && !users.contains(m_privateTarget)) {
        const QString gone = m_privateTarget;
        clearPrivateTarget();
        onSystemMessage(QStringLiteral("%1 已下线，私聊已取消").arg(gone), QStringLiteral("warn"));
    }
}

void ClientWindow::onUserDoubleClicked(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString name = item->data(Qt::UserRole).toString();
    if (name.isEmpty() || name == m_nickname)
        return;

    m_privateTarget = name;
    updatePrivateBar();
    m_input->setFocus();
}

void ClientWindow::clearPrivateTarget()
{
    m_privateTarget.clear();
    updatePrivateBar();
}

void ClientWindow::updatePrivateBar()
{
    if (m_privateTarget.isEmpty()) {
        m_privateBar->setVisible(false);
        m_input->setPlaceholderText(QStringLiteral("输入消息，回车发送…"));
    } else {
        m_privateLabel->setText(QStringLiteral("私聊对象：%1（消息仅对方可见）").arg(m_privateTarget));
        m_privateBar->setVisible(true);
        m_input->setPlaceholderText(QStringLiteral("发送给 %1 的私聊消息…").arg(m_privateTarget));
    }
}

void ClientWindow::sendCurrentText()
{
    const QString text = m_input->text();
    if (text.trimmed().isEmpty())
        return;
    if (!m_client->isLoggedIn())
        return;

    if (m_privateTarget.isEmpty())
        m_client->sendGroupMessage(text);
    else
        m_client->sendPrivateMessage(m_privateTarget, text);

    m_input->clear();
    m_input->setFocus();
}

void ClientWindow::logout()
{
    m_client->disconnectFromServer();
    resetToLogin(QStringLiteral("已退出聊天室"), false);
}

void ClientWindow::resetToLogin(const QString &tip, bool error)
{
    m_stack->setCurrentIndex(0);
    m_titleLabel->setText(QStringLiteral("多线程聊天室"));
    setWindowTitle(QStringLiteral("多线程聊天室 · 客户端"));
    m_connPill->setObjectName(QStringLiteral("PillOff"));
    m_connPill->setText(QStringLiteral("未连接"));
    m_connPill->style()->unpolish(m_connPill);
    m_connPill->style()->polish(m_connPill);

    m_banner->setVisible(false);
    m_input->setEnabled(true);
    m_sendBtn->setEnabled(true);
    m_loginBtn->setEnabled(true);
    m_loginBtn->setText(QStringLiteral("进入聊天室"));
    clearPrivateTarget();
    m_userList->clear();
    m_userCountLabel->setText(QStringLiteral("0 人"));
    setLoginStatus(tip, error);
}

void ClientWindow::setLoginStatus(const QString &text, bool error)
{
    m_loginStatus->setVisible(!text.isEmpty());
    m_loginStatus->setText(text);
    m_loginStatus->setStyleSheet(error
        ? QStringLiteral("color:#dc2626;font-size:12px;")
        : QStringLiteral("color:#64748b;font-size:12px;"));
}

void ClientWindow::appendHtml(const QString &html)
{
    appendHtml(html, Qt::AlignLeft);
}

void ClientWindow::appendHtml(const QString &html, Qt::Alignment alignment)
{
    QTextCursor cursor(m_chatView->document());
    cursor.movePosition(QTextCursor::End);

    QTextBlockFormat blockFormat;
    blockFormat.setAlignment(alignment);
    blockFormat.setTopMargin(3);
    blockFormat.setBottomMargin(3);
    cursor.insertBlock(blockFormat, QTextCharFormat());
    cursor.insertHtml(html);

    QScrollBar *bar = m_chatView->verticalScrollBar();
    bar->setValue(bar->maximum());
}
