
/* info.cc */

#include "info.h"
// #include "str.h" // const lf
// #include "code-qt.h"
#include "edit.h"

#include <QDir>
#include <QScrollBar>
#include <QRegExp>

#ifdef USE_DBUS
   #include <QDBusConnection>
   #if QT_VERSION < 0x050000
      #include <qdbusconnectioninterface.h>
   #else
      #include <QDBusConnectionInterface>
   #endif
   #include <QDBusInterface>
   // #define USE_XLIB
#endif

#ifdef USE_XLIB
   #include <X11/Xlib.h>
   #include <X11/Xatom.h>
#endif

#include <iostream>
using namespace std;

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

Info::Info (WindowIfc * p_win) :
    QTextEdit (p_win),
    win (p_win)
{
    setLineWrapMode (QTextEdit::NoWrap);
    directory = "";
    buffer = "";

    red = QColor ("red");
    green = QColor ("green");
    blue = QColor ("blue");
    gray = QColor ("gray");
    norm = QColor ("black");
    brown = QColor ("brown");
    orange = QColor ("orange");
    yellow = QColor ("yellow");
    cornflowerblue = QColor ("cornflowerblue");
}

/* ---------------------------------------------------------------------- */

void Info::setColor (QTextCursor & cursor, QColor color)
{
   QTextCharFormat format = cursor.charFormat ();
   format.setForeground (color);
   cursor.setCharFormat (format);
}

void Info::setNote (QTextCursor & cursor, QString note)
{
   QTextCharFormat format = cursor.charFormat ();
   format.setProperty (locationProperty, note);
   cursor.setCharFormat (format);
}

void Info::clearNote (QTextCursor & cursor)
{
   QTextCharFormat format = cursor.charFormat ();
   format.clearProperty (locationProperty);
   cursor.setCharFormat (format);
}

void Info::gccLine (QTextCursor cursor, QByteArray line)
{
    bool cont = false;
    QList <QByteArray> words = line.split (' ');
    int cnt = words.size ();
    for (int inx = 0; inx < cnt; inx ++)
    {
        QByteArray word = words [inx];
        bool style = false;
        if (!cont)
        {
            if ((word.endsWith (".c") || word.endsWith (".cc") || word.endsWith (".cpp")))
            {
                setColor (cursor, brown);
                style = true;
            }
        }
        if (!cont)
        {
            if (word.startsWith ("-I"))
            {
                setColor (cursor, green);
                style = true;
            }
            else if ((word.startsWith ("-D") || word.startsWith ("-U")))
            {
                setColor (cursor, orange);
                style = true;
            }
            else if (word.startsWith ("-L"))
            {
                setColor (cursor, cornflowerblue);
                style = true;
            }
            else if (word.startsWith ("-l"))
            {
                setColor (cursor, blue);
                style = true;
            }
            else if (word.startsWith ("-o"))
            {
                setColor (cursor, red);
                style = true;
            }
        }

        bool next_cont = (style && word.length () == 2);
        cursor.insertText (word);

        if ((style && ! next_cont) || cont)
        {
            setColor(cursor, norm);
            cursor.insertText (" "); // necessary to apply normal color
        }
        else
        {
            cursor.insertText (" ");
        }

        cont = next_cont;
    }
}

void Info::modifyLine (QTextCursor cursor, QString line, QString keyword)
{
   QString pattern = "(.*\\s)?([\\.]*\\S*):(\\d\\d*):(\\d\\d*):(\\s*" + keyword + ":)(.*)";
   QRegExp re (pattern);
   int pos = re.indexIn (line);
   QStringList m = re.capturedTexts ();
   if (pos >= 0)
   {
       QString mark = m[2] + ':' + m[3] + ':' + m[4];
       if (directory != "")
          mark = directory + QDir::separator () + mark;
       else
       {
          QFileInfo fi (mark);
          if (fi.isRelative ())
              mark = fi.absoluteFilePath();
       }

       setNote (cursor, mark);
       // cout << "location: " << mark << endl;

       if (m[1] != "")
          cursor.insertText (m[1]);
       setColor (cursor, blue);

       cursor.insertText (m[2]);
       setColor (cursor, norm);

       cursor.insertText (":");
       setColor (cursor, green);

       cursor.insertText (m[3]);
       setColor (cursor, norm);

       cursor.insertText (":");
       setColor (cursor, gray);

       cursor.insertText (m[4]);
       setColor (cursor, red);

       cursor.insertText (m[5]);
       setColor (cursor, orange);

       cursor.insertText (m[6]);
       setColor (cursor, norm);

       clearNote (cursor);
   }
   else
   {
       setColor (cursor, brown);
       cursor.insertText (line);
       setColor (cursor, norm);
   }
}

void Info::directoryLine (QTextCursor cursor, QString line)
{
   QString pattern = "Entering directory '([^']*)'";
   QRegExp re (pattern);
   int pos = re.indexIn (line);
   QStringList m = re.capturedTexts ();

   if (pos >= 0)
   {
       directory = m[0];
       setColor (cursor, orange);
   }
   else
   {
       setColor (cursor, brown);
   }
   cursor.insertText (line);
   setColor (cursor, norm);
}

void Info::pythonLine (QTextCursor cursor, QString line)
{
   QString pattern = "  File (.*), line ([0-9]*)(, in (.*))?";
   QRegExp re (pattern);
   int pos = re.indexIn (line);
   QStringList m = re.capturedTexts ();
   if (pos >= 0)
   {
       QString fileName = m[1];
       QString line = m[2];

       if ((fileName.startsWith ('"') && fileName.endsWith ('"')))
           // fileName = fileName[1:(-1)];
           fileName = fileName.mid (1, fileName.length()-2);

       QString mark = fileName + ':' + line;
       setNote (cursor, mark);

       cursor.insertText ("File ");
       setColor (cursor, blue);

       cursor.insertText (m[1]);
       setColor (cursor, norm);

       cursor.insertText (", line ");
       setColor (cursor, green);

       cursor.insertText (m[2]);
       setColor (cursor, norm);

       if (m[3] != nullptr)
       {
           cursor.insertText (", in ");
           setColor (cursor, orange);

           cursor.insertText (m[3]);
           setColor (cursor, norm);
       }

       clearNote (cursor);
   }
   else
   {
       setColor (cursor, brown);
       cursor.insertText (line);
       setColor (cursor, norm);
   }
}

void Info::commandOneLine (QByteArray line)
{
    QTextCursor cursor = textCursor ();
    cursor.movePosition (QTextCursor::End);

    cursor.insertText (line);
    cursor.insertText ("\n");

    if (line.indexOf ("fatal error:") >= 0)
        modifyLine (cursor, line, "fatal error");
    else if (line.indexOf ("error:") >= 0)
        modifyLine (cursor, line, "error");
    else if (line.indexOf ("warning:") >= 0)
        modifyLine (cursor, line, "warning");
    else if (line.indexOf ("debug:") >= 0)
        modifyLine (cursor, line, "debug");
    else if (line.indexOf ("info:") >= 0)
        modifyLine (cursor, line, "info");
    else if (line.indexOf ("Entering directory ") >= 0)
        directoryLine (cursor, line);
    else if (line.indexOf ("Leaving directory ") >= 0)
    {
        directory = "";
        cursor.insertText (line);
    }
    else if (line.startsWith ("  File "))
        pythonLine (cursor, line);
    else if (line.indexOf ("gcc") >= 0 ||
             line.indexOf ("g++") >= 0 ||
             line.indexOf ("clang") >= 0 ||
             line.indexOf ("clang++") >= 0)
        gccLine (cursor, line);
    else
        cursor.insertText (line);

    cursor.insertText ("\n");
}

void Info::commandDataReady ()
{
    QByteArray data = process.readAll ();
    // for (char c : data)
    int cnt = data.size ();
    for (int inx = 0; inx < cnt; inx ++)
    {
        char c = data [inx];
        if (c == '\n')
        {
            commandOneLine (buffer);
            buffer = "";
        }
        else
        {
            buffer += c;
        }
    }
}

void Info::commandDataFinished ()
{
    if (buffer != "")
    {
        commandOneLine (buffer);
        buffer = "";
    }
    ensureCursorVisible ();
}

void Info::runCommand (QString cmd)
{
   // process = new QProcess (win);

   process.setProcessChannelMode (QProcess::MergedChannels);
   // process.readyRead { commandDataReady (); }
   // process.readyRead = commandDataReady;
   // connect (&process, &QProcess::readyRead, this, &Info::commandDataReady);
   // connect (&process, &QProcess::finished, this, &Info::commandDataFinished);
   connect (&process, SIGNAL (readyRead ()), this, SLOT (commandDataReady ()));
   connect (&process, SIGNAL (finished (int)), this, SLOT (commandDataFinished ()));

   commandOneLine ("RUN " + cmd.toLatin1());
   QStringList args;
   args << "-c" << cmd;
   process.start ("/bin/sh", args);
}

void Info::addText (const char * txt, int len)
{
    for (int inx = 0; inx < len; inx ++)
    {
        char c = txt [inx];
        if (c == '\n')
        {
            commandOneLine (buffer);
            buffer = "";
        }
        else
        {
            buffer += c;
        }
    }
}

/* ---------------------------------------------------------------------- */

void Info::getLocation (QString mark, QString & fileName, int & line, int & column)
{
   QString pattern = "([^:]*)(:([0-9]*)(:([0-9]*))?)?";
   QRegExp re (pattern);
   int pos = re.indexIn (mark);
   if (pos >= 0)
   {
        fileName = re.cap (1);
        QString line_txt = re.cap (3);
        QString column_txt = re.cap (5);
        if (line_txt == "")
            line = 0;
        else
            line = line_txt.toInt ();
        if (column_txt == "")
            column = 0;
        else
            column = column_txt.toInt ();
    }
    else
    {
        fileName = "";
        line = 0;
        column = 0;
    }
}

void Info::mousePressEvent (QMouseEvent * e)
{
    QTextCursor cursor = cursorForPosition (e->pos());
    cursor.select (QTextCursor::WordUnderCursor);
    QTextCharFormat format = cursor.charFormat ();
    QString mark = format.stringProperty (locationProperty);
    if (mark != "")
    {
        QString fileName;
        int line, column;
        getLocation (mark, fileName, line, column);
        if (fileName != "")
        {
            Qt::KeyboardModifiers modifiers = e->modifiers ();
            if (modifiers & Qt::MetaModifier)
            {
                goToLocation (fileName, line, column);
                goToKDevelop (fileName, line, column);
            }
            else
            {
                goToLocation (fileName, line, column);
            }
        }
    }
    super::mousePressEvent (e);
}

void Info::goToLocation (QString fileName, int line, int column)
{
   if (win != nullptr)
       win->openEditor (fileName, line, column);
}

void Info::jumpToPrevMark ()
{
   QTextCursor cursor = textCursor ();
   cursor.movePosition (QTextCursor::StartOfLine);
   bool stop = false;
   bool found = false;
   while (!stop && !found)
   {
       if (!cursor.movePosition (QTextCursor::Up))
           stop = true;
       if (cursor.charFormat().hasProperty (locationProperty))
           found = true;
       if (cursor.atStart())
           stop = true;
   }
   if (found)
   {
       cursor.movePosition (QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
   }
   setTextCursor (cursor);
   ensureCursorVisible ();
   if (found)
   {
       QString mark = cursor.charFormat ().stringProperty (locationProperty);
       QString fileName;
       int line, column;
       getLocation (mark, fileName, line, column);
       goToLocation (fileName, line, column);
       win->showStatus ("");
   }
   else
   {
       win->showStatus ("Begin of file");
   }
}

void Info::jumpToNextMark ()
{
   QTextCursor cursor = textCursor ();
   cursor.movePosition (QTextCursor::StartOfLine);
   bool stop = false;
   bool found = false;
   while (!stop && !found)
   {
       if (!cursor.movePosition (QTextCursor::NextBlock))
           stop = true;
       if (cursor.charFormat ().hasProperty (locationProperty))
           found = true;
       if (cursor.atEnd ())
           stop = true;
   }
   if (found)
   {
       cursor.movePosition (QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
   }
   setTextCursor (cursor);
   ensureCursorVisible ();
   if (found)
   {
       QString mark = cursor.charFormat ().stringProperty (locationProperty);
       QString fileName;
       int line, column;
       getLocation (mark, fileName, line, column);
       win->showStatus ("");
   }
   else
   {
       win->showStatus ("End of file");
   }
}

void Info::jumpToFirstMark ()
{
   QTextCursor cursor = textCursor ();
   cursor.movePosition (QTextCursor::Start);
   setTextCursor (cursor);
   jumpToNextMark ();
}

void Info::jumpToLastMark ()
{
   QTextCursor cursor = textCursor ();
   cursor.movePosition (QTextCursor::End);
   setTextCursor (cursor);
   jumpToPrevMark ();
}

void Info::scrollUp ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepSub);
}

void Info::scrollDown ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepAdd);
}

/* ---------------------------------------------------------------------- */

#ifdef USE_XLIB

// http://stackoverflow.com/questions/151407/how-to-get-an-x11-window-from-a-process-id
// http://github.com/rdesktop/rdesktop/blob/master/ewmhints.c
// http://stackoverflow.com/questions/1201179/how-to-identify-top-level-x11-windows-using-xlib?rq=2

bool get_window_desktop (Display * disp, Window win, unsigned long & desktop)
{
   bool ok = false;
   Atom msg = XInternAtom (disp, "_NET_WM_DESKTOP", False);

   Atom            type;
   int             format;
   unsigned long   nItems;
   unsigned long   bytesAfter;
   unsigned char * prop_return = NULL;

   if (Success == XGetWindowProperty (disp, win, msg, 0, 1, False, XA_CARDINAL,
                                      &type, &format, &nItems, &bytesAfter, &prop_return))
   {
       if (prop_return != NULL)
       {
           desktop = * (unsigned long *) prop_return;
           ok = true;
       }
   }
   // cout << "GET WINDOW DESKTOP " << ok << " " << (void*) win << " " << desktop << endl;
   return ok;
}

void set_current_desktop (Display * disp, unsigned int desktop)
{
    // cout << "SET CURRENT DESKTOP " << desktop << endl;
    // Status status;
    XEvent xevent;

    xevent.type = ClientMessage;
    xevent.xclient.window = DefaultRootWindow (disp);
    xevent.xclient.message_type = XInternAtom (disp, "_NET_CURRENT_DESKTOP", False);
    xevent.xclient.format = 32;
    xevent.xclient.data.l[0] = desktop;
    xevent.xclient.data.l[1] = 0;
    xevent.xclient.data.l[2] = 0;
    xevent.xclient.data.l[3] = 0;
    xevent.xclient.data.l[4] = 0;

    /* bool ok = */ XSendEvent (disp, DefaultRootWindow (disp), False,
                                SubstructureNotifyMask | SubstructureRedirectMask, &xevent);
}

void set_active_window (Display * disp, Window win)
{
    // Status status;
    XEvent xevent;

    xevent.type = ClientMessage;
    xevent.xclient.window = win;
    xevent.xclient.message_type = XInternAtom (disp, "_NET_ACTIVE_WINDOW", False);
    xevent.xclient.format = 32;
    xevent.xclient.data.l[0] = 0;
    xevent.xclient.data.l[1] = 0;
    xevent.xclient.data.l[2] = 0;
    xevent.xclient.data.l[3] = 0;
    xevent.xclient.data.l[4] = 0;

    /* bool ok = */ XSendEvent (disp, DefaultRootWindow (disp), False,
                                SubstructureNotifyMask | SubstructureRedirectMask, &xevent);
}


void activateWindow (Display * disp, Window win)
{
    unsigned long desktop;
    if (get_window_desktop (disp, win, desktop))
    {
       set_current_desktop (disp, desktop);
    }
    set_active_window (disp, win);
}

/* ---------------------------------------------------------------------- */

unsigned long get_window_pid (Display * disp, Window win)
{
   Atom atomPID = XInternAtom (disp, "_NET_WM_PID", true);;
   Atom            type;
   int             format;
   unsigned long   nItems;
   unsigned long   bytesAfter;
   unsigned char * prop_return = NULL;

   unsigned long result = 0;

   if (Success == XGetWindowProperty (disp, win, atomPID, 0, 1, False, XA_CARDINAL,
                                      &type, &format, &nItems, &bytesAfter, &prop_return))
   {
       if (prop_return != NULL)
       {
           result = * (unsigned long *) prop_return;
           XFree (prop_return);
       }
   }

   return result;
}

void get_client_list (Display * disp, int pid)
{
    Atom atom = XInternAtom (disp, "_NET_CLIENT_LIST" , False);
    Atom actualType;
    int format;
    unsigned long numItems, bytesAfter;
    unsigned char * data =0;
    int status = XGetWindowProperty (disp,
                                     XDefaultRootWindow (disp),
                                     atom,
                                     0,
                                     4096, // ~0L,
                                     false,
                                     AnyPropertyType,
                                     & actualType,
                                     & format,
                                     & numItems,
                                     & bytesAfter,
                                     & data);

    if (status >= Success && numItems > 0 && format == 32)
    {
        // cast to proper format, and iterate through values:
        quint32 *array = (quint32*) data;
        for (quint32 k = 0; k < numItems; k++)
        {
            Window win = (Window) array[k];
            if (win != 0)
            {
               // cout << "CLIENT WIN " << (void *) win << endl;
               if (get_window_pid (disp, win) == pid)
               {
                  // cout << "FOUND " << (void *) win << endl;
                  activateWindow (disp, win);
               }
            }
        }
        XFree (data);
    }
}

#if 0
void search (Display * disp, Window win, Atom atomPID, unsigned long pid, int level)
{
   // Get the PID for the current Window.
   Atom            type;
   int             format;
   unsigned long   nItems;
   unsigned long   bytesAfter;
   unsigned char * propPID = NULL;
   bool            found = false;

   if (Success == XGetWindowProperty (disp, win, atomPID, 0, 1, False, XA_CARDINAL,
                                      &type, &format, &nItems, &bytesAfter, &propPID))
   {
       if (propPID != NULL)
       {
           unsigned long answer = * (unsigned long *) propPID;
           // cout << "WIN "  << answer << " " << (void*) win << endl;
           if (answer == pid)
           {
              found = true;
              cout << "FOUND " << answer << " " << (void*) win << endl;
              selectWindow (disp, win);
           }

           XFree (propPID);
       }
   }

   // Recurse into child windows.
   if (! found && level > 0)
   {
      Window    wRoot;
      Window    wParent;
      Window   *wChild;
      unsigned  nChildren;
      if (0 != XQueryTree (disp, win, &wRoot, &wParent, &wChild, &nChildren))
      {
          for (unsigned i = 0; i < nChildren; i++)
              search (disp, wChild[i], atomPID, pid, level-1);
      }
   }
}
#endif

void activateWindowByPid (int pid)
{
   // cout << "ACTIVATE window with pid " << pid << endl;
   Display * disp = XOpenDisplay (0);
   get_client_list (disp, pid);
}

#endif // USE_XLIB

/* ---------------------------------------------------------------------- */

void Info::goToKDevelop (QString fileName, int line, int column)
{
   #ifdef USE_DBUS
      cout << "goToKDevelop" << endl;
      line = line - 1;
      QDBusConnection connection = QDBusConnection::sessionBus ();
      QStringList serviceNames = connection.interface()->registeredServiceNames().value();
      QString prefix = "org.kdevelop.kdevelop-";
      bool found = false;
      // for (QString name : serviceNames)
      int cnt = serviceNames.size ();
      for (int inx = 0; inx < cnt; inx ++)
      {
          QString name = serviceNames [inx];
          // cout << "service " << name << endl;
          if (name.startsWith (prefix))
          {
             // print ("SERVICE", name)
             #ifdef USE_DBUS
             QDBusInterface ifc (name, "/org/kdevelop/DocumentController", "", connection);
             cout << "openDocumentSimple " << fileName << endl;
             ifc.call ("openDocumentSimple", fileName, line, column);
             found = true;
             #ifdef USE_XLIB
                QString pid_str = name.mid (prefix.size ());
                int pid = pid_str.toInt ();
                activateWindowByPid (pid);
             #else
                cout << "Missing xlib" << endl;
             #endif
             #endif
          }
      }
      if (! found)
      {
         cout << "KDevelop application not found" << endl;
      }
   #else
       cout << "Missing dbus" << endl;
   #endif
}

/* ---------------------------------------------------------------------- */

#if 0
void process_data (QTextCursor & cursor, FILE * f)
{
   bool stop = false;
   while (! stop)
   {
      // read line
      char * buf = NULL;
      size_t size = 0;
      ssize_t len = getline (&buf, &size, f);
      if (len >= 0)
      {
         if (len > 0 && buf [len] == 0) len --;
         QString text = QString::fromLatin1 (buf, len);
         free (buf);
         one_line (cursor, text);
      }
      else
      {
         stop = true;
      }
   }
}

void Info::execute (string command)
{
   #ifdef __linux__
      command = command + " 2>&1";
      append ("CMD " + QString::fromStdString (command) + "\n");
      FILE * f = popen (command.c_str (), "r");
      if (f == NULL)
      {
         append (QString::fromStdString ("Cannot execute: " + command));
      }
      else
      {
         QTextCursor cursor = textCursor();
         process_data (cursor, f);
         pclose (f);
      }
   #else
      append (QString::fromStdString ("Cannot execute: " + command));
   #endif
}
#endif

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
