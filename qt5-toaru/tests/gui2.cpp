// Painting bisection for the shared Qt build:
//   gui2 0  - layout with a plain child widget (no text)
//   gui2 1  - QLabel with text (text/font rendering)
//   gui2 2  - QPushButton (style + text)
#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
    int mode = argc > 1 ? std::atoi(argv[1]) : 0;
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "minimal:enable_fonts");
    QApplication app(argc, argv);

    QWidget w;
    w.resize(320, 120);
    QVBoxLayout *layout = new QVBoxLayout(&w);
    if (mode == 0) {
        QWidget *child = new QWidget;
        child->setMinimumSize(100, 40);
        layout->addWidget(child);
    } else if (mode == 1) {
        layout->addWidget(new QLabel(QStringLiteral("Hello")));
    } else {
        layout->addWidget(new QPushButton(QStringLiteral("Quit")));
    }

    fprintf(stderr, "[gui2:%d] before show\n", mode); fflush(stderr);
    w.show();
    fprintf(stderr, "[gui2:%d] after show\n", mode); fflush(stderr);
    QTimer::singleShot(500, &app, &QApplication::quit);
    int rc = app.exec();
    fprintf(stderr, "[gui2:%d] done rc=%d\n", mode, rc); fflush(stderr);
    return rc;
}
