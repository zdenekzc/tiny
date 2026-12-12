#ifndef INFO_H
#define INFO_H

#if QT_VERSION >= 0x040400
   #include <QPlainTextEdit>
#else
   #include <QTextEdit>
   #include <QMouseEvent>
#endif

#include <QProcess>

#include "ifc.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

class Info: public QTextEdit
{
   Q_OBJECT
   public:
      Info (WindowIfc * p_win);
      void runCommand (QString cmd);
      void goToKDevelop (QString fileName, int line, int column);
      void addText (const char * txt, int len);

   private :
      typedef QTextEdit super;

      void gccLine (QTextCursor cursor, QByteArray line);

      void modifyLine (QTextCursor cursor, QString line, QString keyword);
      void directoryLine (QTextCursor cursor, QString line);
      void pythonLine (QTextCursor cursor, QString line);

      void setColor (QTextCursor & cursor, QColor color);
      void setNote (QTextCursor & cursor, QString note);
      void clearNote (QTextCursor & cursor);

      void commandOneLine (QByteArray line);

   private slots:
      void commandDataReady ();
      void commandDataFinished ();

   private :
      void getLocation (QString mark, QString & fileName, int & line, int & col);
      void mousePressEvent (QMouseEvent * e) override;

      void goToLocation (QString fileName, int line, int column);
      void jumpToPrevMark ();
      void jumpToNextMark ();

      void jumpToFirstMark ();
      void jumpToLastMark ();
      void scrollUp ();
      void scrollDown ();

      WindowIfc * win;

      QColor red, green, blue, gray, norm, brown, orange, yellow, cornflowerblue;

      QProcess process;
      QString directory;
      QByteArray buffer;
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

#endif // INFO_H
