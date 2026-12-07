#include "clientwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFont>

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatClient"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    // 支持命令行直接登录，便于在一台电脑上同时启动多个客户端做并发测试
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("多线程聊天室客户端"));
    parser.addHelpOption();
    QCommandLineOption hostOpt(QStringList() << QStringLiteral("s") << QStringLiteral("server"),
                               QStringLiteral("服务器地址"), QStringLiteral("host"),
                               QStringLiteral("127.0.0.1"));
    QCommandLineOption portOpt(QStringList() << QStringLiteral("p") << QStringLiteral("port"),
                               QStringLiteral("服务器端口"), QStringLiteral("port"),
                               QStringLiteral("8888"));
    QCommandLineOption nameOpt(QStringList() << QStringLiteral("n") << QStringLiteral("name"),
                               QStringLiteral("昵称（填写后自动登录）"), QStringLiteral("nickname"));
    parser.addOption(hostOpt);
    parser.addOption(portOpt);
    parser.addOption(nameOpt);
    parser.process(app);

    ClientWindow window;
    window.show();

    const QString nickname = parser.value(nameOpt).trimmed();
    if (!nickname.isEmpty()) {
        const quint16 port = quint16(parser.value(portOpt).toUShort());
        window.autoLogin(parser.value(hostOpt), port, nickname);
    }

    return app.exec();
}
