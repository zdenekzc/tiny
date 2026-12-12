// Minimal GUI: QApplication + empty QWidget + show(), no text/font painting.
#include <QApplication>
#include <QDebug>
#include <QTimer>
#include <QWidget>
#include <cstdio>

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "minimal:enable_fonts");
    QApplication app(argc, argv);
    QWidget w;
    w.resize(160, 120);
    fprintf(stderr, "[gui1] before show\n"); fflush(stderr);
    w.show();
    fprintf(stderr, "[gui1] after show\n"); fflush(stderr);
    QTimer::singleShot(500, &app, &QApplication::quit);
    int rc = app.exec();
    fprintf(stderr, "[gui1] event loop done rc=%d\n", rc); fflush(stderr);
    return rc;
}
