// Widgets smoke test with the minimal QPA plugin (no window system yet).
#include <QApplication>
#include <QDebug>
#include <QFontDatabase>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <cstdio>

// Static Qt5 needs the platform plugin imported explicitly; a shared build
// loads plugins/platforms/libqminimal.so through QPA at run time.
#ifdef QT_STATIC
#include <QtPlugin>
Q_IMPORT_PLUGIN(QMinimalIntegrationPlugin)
#endif

int main(int argc, char **argv)
{
    // The minimal plugin only creates a real (FreeType) font database when
    // the enable_fonts option is passed; without it QFontDatabase is a dummy.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "minimal:enable_fonts");

    fprintf(stderr, "[1] before QApplication\n"); fflush(stderr);
    QApplication app(argc, argv);
    fprintf(stderr, "[2] after QApplication platform=%s\n",
            qPrintable(QGuiApplication::platformName())); fflush(stderr);

    {
        QFontDatabase fdb;
        fprintf(stderr, "[2a] font families=%d\n", fdb.families().size()); fflush(stderr);
    }

    QWidget window;
    QVBoxLayout *layout = new QVBoxLayout(&window);
    QLabel *label = new QLabel(QStringLiteral("Hello ToaruOS from Qt 5.6.3"));
    QPushButton *button = new QPushButton(QStringLiteral("Quit"));
    layout->addWidget(label);
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, &app, &QApplication::quit);

    window.setWindowTitle(QStringLiteral("qt5-toaru"));
    window.resize(480, 200);
    fprintf(stderr, "[3] before show\n"); fflush(stderr);
    window.show();
    fprintf(stderr, "[4] after show\n"); fflush(stderr);

    qDebug() << "platform:" << QGuiApplication::platformName()
             << "fonts:" << QFontDatabase().families().size()
             << "size:" << window.size();

    QTimer::singleShot(2000, &app, &QApplication::quit);
    return app.exec();
}
