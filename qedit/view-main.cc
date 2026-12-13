
/* view-main.cc */

#include "view.h"

#include <QApplication>
#include <QDir>

#include <sys/stat.h> // mkdir

#include "inf.h" // set_error_handlers
#include "code-utils.h"

#ifdef USE_SYMBOLS
   #include "symbols.h"
#endif

#ifdef USE_REDIRECT
   #include "redirect.h"
#endif

#ifdef USE_INVENTOR
   #ifdef USE_QUARTER
      #include <Quarter/Quarter.h>
      using namespace SIM::Coin3D::Quarter;
   #else
      #include <Inventor/Qt/SoQt.h>
   #endif
#endif

USING_NAMESPACE

/* ---------------------------------------------------------------------- */

#include <QStyleFactory>
#ifdef USE_CMFB
   #include "cmfb-qws.h"
#endif

int main (int argc, char * argv [])
{
    set_error_handlers ();
    enable_error_trace ();
    #ifdef USE_REDIRECT
       setup_qt_messages  ();
    #endif

    /* application */

    #ifdef USE_CMFB
       /* Qt 4.4.3 for Embedded Linux (QWS) on the cmfb backend (../qt4/cmfb-qws.cpp) */
       cmfb_qt_init ();
       QApplication app (argc, argv, QApplication::GuiServer);
    #else
       QApplication app (argc, argv);
    #endif

    QDir dir;
    // dir.cd ("src"); // !?
    // dir.cd ("qview");  // !?
    dir.cd (QCoreApplication::applicationDirPath ()); // !?
    dir.mkdir ("../_output");
    // #include <sys/stat.h>
    // mkdir ("../_output", 0775);

    #ifdef USE_INVENTOR
       #ifdef USE_QUARTER
          Quarter::init ();
       #else
          SoQt::init ((QWidget*) NULL); // after QApplication
       #endif
    #endif

    /* style */

    // for (QString key : QStyleFactory::keys())
    //   cout << key.toStdString () << endl;
    // app.setStyle ("Fusion");


    app.setStyleSheet ("QTabBar::tab:selected {color: blue }"
                       "QWidget {font-size: 12pt}"
                       "Edit {font-family: \"Luxi Mono\" ; font-size: 14pt}"
                       "Edit { background-color: white}"
                       "Tree { background-color: white}"
                       "PropertyTable { background-color: white}"
                       // "QToolTip { color: #000; background-color: yellow; border 1px solid}"
                       );

    // app.setStyle (QStyleFactory::create ("Fusion"));

    #ifdef USE_DARKMODE
    app.setPalette(QPalette(
        QBrush(QColor(190, 192, 193)),
        QBrush(QColor(46,47,48)),
        QBrush(QColor(69,70,72)),

        QBrush(QColor(30,30,31)),
        QBrush(QColor(190, 192, 193)),
        QBrush(QColor(190, 192, 193)),

        QBrush(QColor(220,220,220)),
        QBrush(QColor(30, 30, 30)),
        QBrush(QColor(46,47,48))
    ));
    #endif

    /* icon paths */

    #if QT_VERSION >= 0x040600
       QIcon::setThemeName ("oxygen");
    #endif

    #if QT_VERSION >= 0x050c00
        QIcon::setFallbackThemeName ("breeze");
        // QIcon::setFallbackThemeName ("mate");

        try
        {
          QStringList paths = QIcon::fallbackSearchPaths ();
          paths.append ("/usr/share/kdevelop/pics");
          paths.append ("/usr/share/icons/breeze/apps/48");
          paths.append ("/usr/share/icons/mate/48x48/apps");
          paths.append ("/usr/share/icons/mate/48x48/actions");
          QIcon::setFallbackSearchPaths (paths);
        }
        catch (exception & e)
        {
        }
    #endif

    /* icons */

    defineIcon ("namespace", "namespace");
    defineIcon ("class",     "code-class");
    defineIcon ("enum",      "code-class");
    defineIcon ("function",  "code-function");
    defineIcon ("variable",  "field");
    defineIcon ("type",      "typedef");
    defineIcon ("block",     "code-block");

    defineIcon ("assign",     "edit-rename");
    defineIcon ("call",       "draw-rectangle");
    // defineIcon ("define",     "draw-polygon");
    defineIcon ("with",       "draw-ellipse");
    defineIcon ("nothing",    "draw-donut");

    defineIcon ("local-variable", "view-list-text");
    defineIcon ("local-declare",  "view-list-tree");
    defineIcon ("local-define",   "view-list-details");

    /* colors */

    defineColor ("ink",   QColor (0, 0, 0));
    defineColor ("paper", QColor (255, 255, 255));

    defineColor ("namespace", "green");
    defineColor ("class",     "blue");
    defineColor ("function",  "brown");
    defineColor ("variable",  "orange");

    defineColor ("attr",      "orange");
    defineColor ("clang",     "cornflowerblue");

    defineColor ("foreign",   "lime");
    defineColor ("read",      "chartreuse");
    defineColor ("write",     "darkgreen");

    defineColor ("signal",    "red");
    defineColor ("slot",      "green");
    defineColor ("method",    "blue");
    defineColor ("property",  "orange");

    defineColor ("unknown",   "red");
    defineColor ("null",      "orangered");

    /* window */

    Window w;

    #ifdef USE_REDIRECT
       setup_redirection (w.getInfo());
    #endif

    w.resize (1200, 800);
    w.show ();

    /* cecko: qview.bin --run-c | --run-nasm | --run-basic | --run-cmm | --run-py SOUBOR - akce Run bez obsluhy
       (--run-cmm: Run / C-- => ../_output/_output.cpp, u .t ToQtCpp; --run-py: C-- to Python)
       (kontrola prekladu z IDE: QT_QPA_PLATFORM=offscreen), panel Info na stdout, konec */
    QStringList args = app.arguments ();
    if (args.size () == 3 && args [1].startsWith ("--run-"))
    {
        w.openEditor (args [2]);
        if (args [1] == "--run-c") w.runCmmToC ();
        else if (args [1] == "--run-nasm") w.runNasm ();
        else if (args [1] == "--run-basic") w.runBasic ();
        else if (args [1] == "--run-cmm") w.runCmm ();
        else if (args [1] == "--run-py") w.runCmmToPy ();
        else { fprintf (stderr, "qview: unknown option %s\n", args [1].toLocal8Bit ().constData ()); return 1; }
        printf ("%s\n", w.getInfo ()->toPlainText ().toLocal8Bit ().constData ());
        return 0;
    }

    // w.openEditor ("../input/example.py");
    w.removeEmptyEditor ();

    #ifdef USE_UI_VIEW
       w.openEditor ("../input/example.ui");
    #endif

    #ifdef USE_JS
       // w.openEditor ("../input/example.js");
       // w.runJS ();
    #endif

    /* cecko: ukazky v ../input (openDemo pridava "../input/") */
    w.addDemo ("example.c", "Run / C-- to C, Run / NASM, Run / Basic");
    w.addDemo ("overload.c", "pretizene funkce a metody");
    w.addDemo ("avl.c");
    w.addDemo ("dama.c", "Run / Basic");
    w.addDemo ("error.c", "chyba prekladu - hlaseni v panelu Info");

    // debugWithLLDB (&w, "a.out");

    // w.info->append ("info line");
    // w.runCmm ();

    /* qedit [FILE]: open the file given on the command line (the ToaruOS
       launcher uses this to start on /extras/examples/tcc_hello.c). */
    if (args.size () == 2 && !args [1].startsWith ("--"))
        w.openEditor (args [1]);
    else
        w.openEditor ("../input/example.c"); // cecko: ../input (tests/examples/classes.cc)
    // w.openEditor ("../input/example-library.cc");
    // w.openEditor ("../input/example-qt.cc");
    // w.openEditor ("../input/example-qt-interpreter.cc");
    // w.openEditor ("../input/example-gtk.opt");
    // w.openEditor ("../input/example-gtk.cc");

    // w.openEditor ("../input/application.t");
    // w.openEditor ("../input/button.t");
    // w.openEditor ("../input/component.t");
    // w.openEditor ("../input/win.t");
    // w.openEditor ("../input/window.t");

    // w.openEditor ("../input/test/test-button.cc");
    // w.openEditor ("../input/test/basic.t");

    // w.openEditor ("../input/test/test-instr.cc");
    // w.openEditor ("../input/test/cls.t");
    // w.openEditor ("../input/test/lexer0.cc");
    // w.openEditor ("../input/test/lexer.cc");

    // w.openEditor ("../input/test/code-qt-object.t");
    // w.openEditor ("../input/test/code.t");
    // w.openEditor ("../input/test/declarations.h");
    // w.openEditor ("../input/test/example-cls.cc");
    // w.openEditor ("../input/test/example-string.cc");
    // w.openEditor ("../input/test/header.cc");
    // w.openEditor ("../input/test/import.t");
    // w.openEditor ("../input/test/objects.t");
    // w.openEditor ("../input/test/test-qt.cc");
    // w.openEditor ("../input/test/test.g");
    // w.openEditor ("../input/test/test-view.cc");
    // w.openEditor ("../input/test/used-declarations.t");
    // w.openEditor ("../input/test/widget.t");
    // w.openEditor ("../input/test/xml.t");
    // w.openEditor ("../input/test/xml-example.t");

    // w.openEditor ("gccplugin/_output/output-qt5.cpp");
    // w.openEditor ("cmm/cmm.g");

    // w.openEditor ("gram/code.h");
    // w.openEditor ("cmm/cmm_data.hpp");
    // w.openEditor ("/mnt/disk8/big/build-qt/_library/qt-2.2.2/src/widgets/qlistview.h");
    // w.openEditor ("/mnt/disk8/big/build-qt/_library/qt-2.2.2/src/widgets/qpushbutton.h");
    // w.openEditor ("/usr/include/qt5/QtWidgets/qpushbutton.h");
    // w.openEditor ("/usr/include/qt5/QtWidgets/qtreewidget.h");

    /*
    w.openEditor ("../input/test-qt4/test-qt4.opt");
    w.openEditor ("../input/test-qt4/test-qt4.cc");

    w.openEditor ("../input/test-qt5/test-qt5.opt");
    w.openEditor ("../input/test-qt5/test-qt5.cc");

    w.openEditor ("../input/test-qt2/test-qt2.opt");
    w.openEditor ("../input/test-qt2/test-qt2.cc");

    w.openEditor ("../input/test-gtk/test-gtk.opt");
    w.openEditor ("../input/test-gtk/test-gtk.cc");

    w.openEditor ("../input/test-fltk/test-fltk.opt");
    w.openEditor ("../input/test-fltk/test-fltk.cc");
    */

    /*
    Edit * e = getEditor ("../input/example-cls.cc");
    // e->setPlainText ("...");
    QTextCursor c = e->textCursor ();
    c.movePosition (QTextCursor::Start, QTextCursor::MoveAnchor);
    c.movePosition (QTextCursor::End, QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat ();
    fmt.setForeground (QColor ("blue"));
    // fmt.setBackground (QColor ("blue"));
    // fmt.setUnderlineStyle (QTextCharFormat::SingleUnderline);
    c.mergeCharFormat (fmt);
    // c.setCharFormat (fmt);
    */

    #ifdef USE_INVENTOR
       #ifdef USE_QUARTER
          int code = app.exec ();
          // Quarter::clean ();
          return code;
       #else
          int code = app.exec ();
          SoQt::done ();
          return code;
       #endif
    #else
       /*
       int code = 0;
       if (sigsetjmp(ide_recovery_point, 1) == 0)
       {
           try
           {
               // Zde běží vaše IDE / vadný kód
               // Pokud selže catch (...), propadne se to do my_terminate_handler
              code = app.exec ();
           }
           catch (...)
           {
               std::cout << "Chyceno standardně." << std::endl;
           }
       }
       else
       {
           std::cout << "[Zotaveno přes SEH/Terminate] IDE pokračuje dál!" << std::endl;
       }
       return code;
       */
       return app.exec ();
    #endif
}

#ifdef USE_EXAMPLE1
   #include "example1.cc" /* gibbon: z example1.t (nastroj cmm) - v cecko neni */
#endif

/* ---------------------------------------------------------------------- */

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
