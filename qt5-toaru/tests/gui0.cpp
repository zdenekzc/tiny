// QtGui startup bisection: does the crash happen in static initialisation or
// in QGuiApplication?  No platform plugin import on purpose - if we get to
// QGuiApplication the missing plugin aborts with a message instead of a crash.
#include <QGuiApplication>
#include <cstdio>

int main(int argc, char **argv)
{
    fprintf(stderr, "[gui0] main entered\n"); fflush(stderr);
    QGuiApplication app(argc, argv);
    fprintf(stderr, "[gui0] QGuiApplication constructed\n"); fflush(stderr);
    return 0;
}
