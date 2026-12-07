#include "serverwindow.h"

#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatServer"));
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));

    ServerWindow window;
    window.show();

    return app.exec();
}
