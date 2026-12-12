// Visible window test for the toaru QPA plugin: title bar with the usual
// decorator buttons, resizable edges, windows larger than 640x480.
//
// QTWIN_LOG=/dev/ttyS0 (default) receives move/resize/geometry lines.
// QTWIN_ANIM=1 animates the size, for flicker captures.
#include <QApplication>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <cstdio>

static QFile *g_log = nullptr;

static void logLine(const QString &text)
{
    if (g_log && g_log->isOpen()) {
        g_log->write(text.toUtf8());
        g_log->write("\n");
        g_log->flush();
    }
}

class Canvas : public QWidget
{
public:
    Canvas(QWidget *parent = nullptr) : QWidget(parent) { setMinimumSize(200, 100); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(0x20, 0x60, 0xc0));
        p.setPen(QColor(255, 255, 255));
        QFont f = p.font();
        f.setPixelSize(28);
        f.setBold(true);
        p.setFont(f);
        p.drawText(rect().adjusted(16, 16, -16, -16),
                   Qt::AlignLeft | Qt::AlignTop,
                   QStringLiteral("Qt 5.6.3 on ToaruOS"));
        f.setPixelSize(18);
        f.setBold(false);
        p.setFont(f);
        p.drawText(rect().adjusted(16, 56, -16, -16),
                   Qt::AlignLeft | Qt::AlignTop,
                   QStringLiteral("content %1 x %2").arg(width()).arg(height()));
        p.setPen(QPen(QColor(255, 255, 0), 3));
        p.drawRect(rect().adjusted(1, 1, -2, -2));
        p.setPen(QPen(QColor(255, 255, 255, 90), 1));
        for (int x = 40; x < width(); x += 40)
            p.drawLine(x, 0, x, height());
        for (int y = 40; y < height(); y += 40)
            p.drawLine(0, y, width(), y);
    }
};

class TestWindow : public QWidget
{
public:
    TestWindow()
    {
        setWindowTitle(QStringLiteral("Qt 5.6.3 / ToaruOS"));
        QVBoxLayout *layout = new QVBoxLayout(this);
        QLabel *label = new QLabel(QStringLiteral("decorated, resizable Qt window"));
        label->setAlignment(Qt::AlignCenter);
        QFont lf = label->font();
        lf.setPixelSize(20);
        label->setFont(lf);
        layout->addWidget(label);
        layout->addWidget(new Canvas, 1);
        QPushButton *quit = new QPushButton(QStringLiteral("Quit"));
        connect(quit, &QPushButton::clicked, qApp, &QApplication::quit);
        layout->addWidget(quit);
        resize(800, 600);          // larger than 640x480
        move(200, 150);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        logLine(QStringLiteral("resize %1x%2").arg(width()).arg(height()));
        QWidget::resizeEvent(event);
    }
    void moveEvent(QMoveEvent *event) override
    {
        logLine(QStringLiteral("move %1,%2").arg(x()).arg(y()));
        QWidget::moveEvent(event);
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    const QByteArray logPath = qgetenv("QTWIN_LOG");
    g_log = new QFile(logPath.isEmpty() ? QStringLiteral("/dev/ttyS0")
                                        : QString::fromLocal8Bit(logPath));
    g_log->open(QIODevice::WriteOnly | QIODevice::Append);
    logLine(QStringLiteral("window5 start, platform=%1")
            .arg(QGuiApplication::platformName()));

    TestWindow w;
    w.show();
    QTimer::singleShot(1500, &w, [&w] {
        w.raise();
        w.activateWindow();
        logLine(QStringLiteral("activated"));
    });

    logLine(QStringLiteral("shown content %1x%2 at %3,%4")
            .arg(w.width()).arg(w.height()).arg(w.x()).arg(w.y()));

    if (qEnvironmentVariableIsEmpty("QTWIN_STATIC")) {
        QTimer::singleShot(3000, &w, [&w] {
            w.resize(1000, 700);       // much larger than 640x480
            logLine(QStringLiteral("requested 1000x700"));
        });
        QTimer::singleShot(6000, &w, [&w] {
            w.move(80, 60);
            logLine(QStringLiteral("requested move 80,60"));
        });
    }

    if (!qEnvironmentVariableIsEmpty("QTWIN_ANIM")) {
        QTimer *anim = new QTimer(&w);
        bool *big = new bool(false);
        QObject::connect(anim, &QTimer::timeout, &w, [&w, big] {
            *big = !*big;
            w.resize(*big ? 1000 : 800, *big ? 700 : 600);
        });
        anim->start(60);
        QTimer::singleShot(20000, anim, &QTimer::stop);
        QTimer::singleShot(20000, &w, [&w] { w.resize(900, 650); });
        logLine(QStringLiteral("animation enabled"));
    }

    return app.exec();
}
