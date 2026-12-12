// Core-only smoke test: strings, containers, the event loop and the thread pipe.
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTimer>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    QStringList parts = QStringLiteral("Qt 5.6.3 for ToaruOS").split(QLatin1Char(' '));
    qDebug() << "hello from" << parts.join(QLatin1Char('_'))
             << "sh:" << QFile::exists(QStringLiteral("/bin/sh"))
             << "pid:" << QCoreApplication::applicationPid();

    QTimer::singleShot(0, &app, &QCoreApplication::quit);
    return app.exec();
}
