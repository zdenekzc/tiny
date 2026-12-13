
/* view.cc */

#include "view.h"

// #define USE_AREA
// #define USE_BUILDER
// #define USE_FILES
// #define USE_GREP
// #define USE_JS

// #define USE_HTML

// #define USE_UI_VIEW
// #define USE_UI_LOADER
// #define USE_FORM_BUILDER
// #define USE_DESIGNER
// #define USE_DBUS

// #define USE_CMM

// #define USE_CLANG
// #define USE_CLANG_AST
// #define USE_LIBCLANG
// #define USE_LIBTOOLING
// #define USE_JIT
// #define USE_JIT_NEW
// #define USE_INSTRUCTIONS
// #define USE_DEBUGGER

#ifdef USE_KTEXT
   #include <KTextEditor/Document>
   #include <KTextEditor/View>
   #include <KTextEditor/Editor>
   // -I /usr/include/KF5
   // -I /usr/include/KF5/KXmlGui
   // -I /usr/include/KF5/KSyntaxHighlighting
   // -I /usr/include/KF5/KParts
   // -I /usr/include/KF5/KTextEditor
   // -lKF5TextEditor
   // dnf install kf5-ktexteditor-devel
#endif

#include "code-utils.h"
#ifdef USE_UI_LOADER
   #include "qt-tree.h"
#endif
#include "colorbutton.h"
#include "toolbutton.h"

#ifdef USE_AREA
   #include "area.h"
#endif

#ifdef USE_BUILDER
   #include "builder.h"
#endif

#ifdef USE_FILE_MANAGER

   #include "filemanager.h"
   #include "fileworkspaceview.h"
#endif

#ifdef USE_INVENTOR
  #include "inventor.h"
#endif

#ifdef USE_HTML
   #include "html.h"
#endif

#ifdef USE_JS
   #include "js.h"
#endif

#ifdef USE_INVENTOR
   #include "inventor.h"
#endif

#ifdef USE_QDEMO
   #include "jsonio.h"
   #include "xmlio.h"
   #include "board.h"
#endif

#ifdef USE_CHART
   #include "chart.h"
#endif

#ifdef USE_SQL
   #include "db.h"
#endif

#ifdef USE_SVG
   #include "svg.h"
#endif

#ifdef USE_DBUS
   #include "ui-dbus.h"
#endif

#ifdef USE_SOCKET
   #include "socket.h"
#endif

#ifdef USE_LIBSSH
   #include "remote.h"
#endif

#ifdef USE_DESIGNER
   #include "ui-designer.h"
#endif

#ifdef USE_UI_VIEW
   #include "ui-view.h"
#endif

#ifdef USE_GRAM
   #include "gram_incl.h"
   // do not use "grammar.h" ... conflict with Python/grammar.h
#endif

#ifdef USE_CMM
   #include "cmm_data.hpp"
   #include "cmm_parser.hpp"
   #if 0 /* qt-headers: only the pasm backend is left in ../cmm */
   #include "c2c.h"
   #endif
   #include "c2cpp.h"        /* ToCpp */
   #include "code-comp.h"
   #if 0 /* qt-headers: removed backends */
   #include "c2cpp-qt.h"     /* ../cmm/c2cpp-qt.h - ToQtCpp (C++ with Qt owner blocks) */
   #include "c2py-qt.h"      /* ../cmm/c2py-qt.h - ToQtPy (Python with Qt owner blocks) */
   #endif
   #include "code-tree.h"
   #include "code-import.h"
   #if 0 /* qt-headers: removed backend */
   #include "basic.h"        /* cecko: ../cmm/basic.h - basic_run (--basic) */
   #endif
   #include "cmm-classes.h"  /* cecko: resolve_program_late_names, resolve_overloads */
   #include "cmm-front.h"    /* cecko: text programu jako cmm.bin (sablony, vyjimky) */
   #include "instr-asm.h"    /* cecko: pasm_compile (--pasm) */
   #ifdef USE_UI_LOADER
      #include "qt-import.h"
      #include "qt-tree.h"
      #include "qt-load-cmm.h"
      #include "qt-load-lexer.h"
   #endif
#endif

#include "instr-asm.h"
#ifdef USE_ASM_JIT
#endif

#ifdef USE_CLANG_AST
   #include "clang-ast.h"
#endif

#ifdef USE_LIBCLANG
   #include "clang-libclang.h"
#endif

#ifdef USE_LIBTOOLING
   #include "clang-libtooling.h"
#endif

#ifdef USE_JIT
   #include "clang-jit.h"
#endif

#ifdef USE_JIT_NEW
   #include "clang-jit-new.h"
#endif

#ifdef USE_INSTRUCTIONS
   // #include "instr-examples.h"
   #include "instr.h"
#endif

#ifdef USE_COMPILER
    #include "clang-compiler.h"
#endif

#ifdef USE_DEBUGGER
   #include "clang-debugger.h"
#endif

#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QHeaderView>
#include <QStatusBar>
#include <QStackedWidget>

#include <QShortcut>
#include <QObject>

#include <QDir>
#include <QFile>
#include <QStringList>
#include <QStandardItem>

#include <QProcess>
#include <QLibrary>

#include <sys/stat.h> // mkdir
#include <sys/wait.h>  // waitpid for the Examples menu
#include <unistd.h> //sleep
#include <errno.h>
#include <string.h>

#include <iostream>
#include "inf.h" // set_error_handlers
#include "str.h"
#include "conv.h"
#include "textio.h"

#include "opt.h"
#ifdef USE_SYMBOLS
   #include "symbols.h"
#endif

// #include "lexer.h" /* cecko: nepouziva se (gibbon src/utils) */

// #include "example1.hpp"
// #include "example1.ipp"

// #include "gram_code.h"

OPEN_NAMESPACE

inline QString str (string s) { return QString::fromStdString (s); }
inline QString num (int n) { return QString::number (n); }

/* ---------------------------------------------------------------------- */

/* cecko: misto try / catch (IOException, LexerException) - chyba prekladace
   (error v ../gram/inf.cc) skoci pres longjmp zpet na setjmp na zacatku akce Run;
   bez pripraveneho bodu navratu by error () ukoncil cele IDE (exit) */

class CmmErrorGuard
{
public:
   CmmErrorGuard () { error_jump_ready = true; }
   ~ CmmErrorGuard () { error_jump_ready = false; }   // normalni konec akce
};

static void showCompilerError (Info * info, Edit * edit)
{
   info->append (str (last_error_file_name) + ":" + num (last_error_line) + ":" + num (last_error_column) +
                 ": error: " + str (last_error_msg));
   if (edit != nullptr && last_error_line > 0)
      edit->selectLine (last_error_line);
}

#ifdef USE_CMM
/* cecko: hlavicky C-- (../cmm/include vedle cmm.bin) */
static string cecko_sys_dir ()
{
   return QCoreApplication::applicationDirPath ().toStdString () + "/../cmm/include";
}

/* cecko: preklad jako cmm.bin --c / --nasm / --basic (../cmm/cmm_main.cc) */
static CmmDeclSect * cecko_parse (CmmInitCompiler * parser, string fileName, string sys_dir)
{
   // jako cmm.bin (cmm-front.cc): jednotka, sablony (Sequence, Dictionary), for ( : ), vyjimky
   Sequence <string> incl_dirs;
   Sequence <string> defines;
   setup_parser (parser, incl_dirs, defines, sys_dir);
   cmm_import_classes = true;   // IDE: i komponenty Qt (cmm.bin jen s --import-classes)
   CmmDeclSect * decl_list = cmm_parse_source (parser, incl_dirs, defines, sys_dir, fileName, false);
   // stejne pruchody jako cmm.bin (cmm-passes.cc); lifetime: CmmDestroyStat / CmmReturnCleanStat
   // (basic, C, pasm, LLVM je zpracovavaji)
   run_semantic_passes (decl_list, sys_dir);
   // the whole lowering phase as cmm.bin (temps, copy-ctors, ctors, cond-temps, lifetime);
   // since plan step 7.11 (2026-12-06) the IDE ran only the last two - C output differed
   run_lowering (decl_list, true, true, true);   // cmm-passes.cc
   return decl_list;
}
#endif

/* ---------------------------------------------------------------------- */

void addToolButtons (QToolBar * page)
{
    addToolButton (page, "rectangle");
    addToolButton (page, "ellipse");
    addToolButton (page, "line");
}

/* ---------------------------------------------------------------------- */

void Window::addMenuItem (QMenu * menu, QString title, QObject * obj, const char * slot, const char * shortcut, const char * note)
{
   QAction * act = new QAction (title, menu);
   if (shortcut != NULL)
   {
      act->setShortcut (QKeySequence (shortcut));
   }
   if (note != NULL)
   {
      act->setToolTip (note);
      act->setStatusTip (note);
   }
   QObject::connect (act, SIGNAL(triggered ()), obj, slot);
   menu->addAction (act);
}

void Window::addView (QString title, QWidget * widget)
{
    int inx = tabs->addTab (widget, title);
    tabs->setCurrentIndex (inx);
}

void Window::addDemo (QString file_name, const char * note)
{
    addMenuItem (demoMenu, file_name, this, SLOT (openDemo ()), "", note);
}

void Window::addDemoSeparator ()
{
    demoMenu->addSeparator ();
}

void Window::addExample (QString file_name)
{
    QFileInfo fi (file_name);
    QAction * act = new QAction (fi.fileName (), examplesMenu);
    act->setData (file_name);
    act->setToolTip (file_name);
    act->setStatusTip (file_name);
    QObject::connect (act, SIGNAL(triggered ()), this, SLOT (runExample ()));
    examplesMenu->addAction (act);
}

/* ---------------------------------------------------------------------- */

#define ADD_SHORTCUT(func, shortcut) \
   { \
      QShortcut * act = new QShortcut (this);\
      act->setObjectName (#func); \
      act->setKey (QKeySequence (shortcut)); \
      act->setContext (Qt::ApplicationShortcut); \
      connect (act, SIGNAL (activated ()), this, SLOT (func ())); \
   }

#define ADD_FUNC(name) \
   void Window::name () \
   { \
      Edit * edit = getEditor (); \
      if (edit != NULL) \
         edit->name (); \
   }

#define ADD_CALL(name, call) \
   void Window::name () \
   { \
      Edit * edit = getEditor (); \
      if (edit != NULL) \
         edit->call (); \
   }

ADD_CALL (find, findText)
ADD_FUNC (findPrev)
ADD_FUNC (findNext)
ADD_CALL (replace, replaceText)
ADD_FUNC (findSelected)
ADD_FUNC (findIncremental)
ADD_FUNC (goToLine)
// ADD_FUNC (findInFiles)

ADD_FUNC (indent)
ADD_FUNC (unindent)

ADD_FUNC (comment)
ADD_FUNC (uncomment)

ADD_FUNC (setBookmark)
ADD_CALL (prevBookmark, gotoPrevBookmark)
ADD_CALL (nextBookmark, gotoNextBookmark)
ADD_FUNC (clearBookmarks)

ADD_FUNC (enlargeFont)
ADD_FUNC (shrinkFont)

ADD_CALL (prevFunction, gotoPrevFunction)
ADD_CALL (nextFunction, gotoNextFunction)

ADD_FUNC (moveLinesUp)
ADD_FUNC (moveLinesDown)

ADD_FUNC (saveFile)
ADD_FUNC (saveFileAs)
ADD_FUNC (reloadFile)

/* ---------------------------------------------------------------------- */

Window::Window (WindowIfc * parent) :
   WindowIfc (parent)
{
   global_window = this;
   editor_scope = nullptr;
   output_branch = nullptr;

   /* File Menu */

   fileMenu = menuBar()->addMenu ("&File");
   addMenuItem (fileMenu, "&Open ...", this, SLOT (openFile ()), "Ctrl+O");
   addMenuItem (fileMenu, "&Save", this, SLOT (saveFile ()), "Ctrl+S");
   addMenuItem (fileMenu, "Save &As ...", this, SLOT (saveFileAs ()), "Ctrl+Shift+S");
   addMenuItem (fileMenu, "&Reload", this, SLOT (reloadFile ()));
   #ifdef USE_QDEMO
      fileMenu->addSeparator ();
      addMenuItem (fileMenu, "Open JSON", this, SLOT (openJsonFile ()));
      addMenuItem (fileMenu, "Save JSON", this, SLOT (saveJsonFile ()));
      addMenuItem (fileMenu, "Open XML", this, SLOT (openXmlFile ()));
      addMenuItem (fileMenu, "Save XML", this, SLOT (saveXmlFile ()));
   #endif
   fileMenu->addSeparator ();
   addMenuItem (fileMenu, "&Quit", this, SLOT (quit ()), "Ctrl+Q");

   /* Edit Menu */

   editMenu = menuBar()->addMenu ("&Edit");
   addMenuItem (editMenu, "&Indent", this, SLOT (indent ()), "Ctrl+I");
   addMenuItem (editMenu, "&Unindent", this, SLOT (unindent ()), "Ctrl+U");
   editMenu->addSeparator ();
   addMenuItem (editMenu, "Comment", this, SLOT (comment ()), "Ctrl+D");
   addMenuItem (editMenu, "Uncomment", this, SLOT (uncomment ()), "Ctrl+E");
   editMenu->addSeparator ();
   addMenuItem (editMenu, "&Find", this, SLOT (find ()), "Ctrl+F");
   addMenuItem (editMenu, "&Replace", this, SLOT (replace ()), "Ctrl+R");
   addMenuItem (editMenu, "Find &Next", this, SLOT (findNext ()), "F3");
   addMenuItem (editMenu, "Find &Previous", this, SLOT (findPrev ()), "Shift+F3");
   addMenuItem (editMenu, "Find Selected", this, SLOT (findSelected ()));
   addMenuItem (editMenu, "Find Incremental", this, SLOT (findIncremental ()));
   addMenuItem (editMenu, "Go to &Line", this, SLOT (goToLine ()), "Ctrl+G");
   #ifdef USE_GREP
     addMenuItem (editMenu, "&Grep", this, SLOT (findInFiles ()), "F2");
   #endif
   editMenu->addSeparator ();
   addMenuItem (editMenu, "Set Bookmark", this, SLOT (setBookmark ()), "Ctrl+B");
   addMenuItem (editMenu, "Previous Bookmark", this, SLOT (prevBookmark ()), "Alt+PgUp");
   addMenuItem (editMenu, "Next Bookmark", this, SLOT (nextBookmark ()), "Alt+PgDown");
   addMenuItem (editMenu, "Clear All Bookmarks", this, SLOT (clearBookmarks ()));
   editMenu->addSeparator ();
   addMenuItem (editMenu, "Previous Function", this, SLOT (prevFunction ()), "Alt+Up");
   addMenuItem (editMenu, "Next Function", this, SLOT (nextFunction ()), "Alt+Down");
   editMenu->addSeparator ();
   addMenuItem (editMenu, "Move Lines Up", this, SLOT (moveLinesUp ()), "Ctrl+Shift+Up");
   addMenuItem (editMenu, "Move Lines Down", this, SLOT (moveLinesDown ()), "Ctrl+Shift+Down");
   // editMenu->addSeparator ();
   // addMenuItem (editMenu, "Code Completion", this, SLOT (complete ()), "Ctrl+Space");

   /* View Menu */

   viewMenu = menuBar()->addMenu ("&View");

   addMenuItem (viewMenu, "Enlarge Font", this, SLOT(enlargeFont ()), "Ctrl++");
   addMenuItem (viewMenu, "Shrint Font", this, SLOT(shrinkFont ()), "Ctrl+-");
   viewMenu->addSeparator ();

   #ifdef USE_UI_VIEW
      addMenuItem (viewMenu, "Show &UI", this, SLOT(showUI ()));
   #endif

   #ifdef USE_DESIGNER
      addMenuItem (viewMenu, "&Local Designer", this, SLOT(showLocalDesigner ()), "", "displayUiDesigner in ui-designer.cc");
      addMenuItem (viewMenu, "Qt &Designer", this, SLOT(showDesigner ()), "", "qtdesigner with plugin form qdesigner directory");
   #endif

   #ifdef USE_UI_VIEW
      addMenuItem (viewMenu, "Show Qt &Classes", this, SLOT (showQtClasses ()), "", "displayQtClasses in qt-tree.cc");
      addMenuItem (viewMenu, "Show Qt &Object", this, SLOT (showQtObject ()), "", "qt_load_lexer in qt-load-lexer.cc");
      addMenuItem (viewMenu, "Show CmmQt Code", this, SLOT (showCmmQt ()), "", "qt_load_cmm in qt-load-cmm.cc"); // incomplete
   #endif

   viewMenu->addSeparator ();

   #ifdef USE_SYMBOLS
      addMenuItem (viewMenu, "Show &Libraries", this, SLOT(showLibraries ()), "", "symbols.cc");
   #endif

   viewMenu->addSeparator ();
   #ifdef USE_AREA
      #ifdef USE_SQL
         addMenuItem (viewMenu, "Show &SQL Table", this, SLOT(showSqlTable ()));
      #endif
      #ifdef USE_CHART
         addMenuItem (viewMenu, "Show Chart", this, SLOT(showChart ()));
      #endif
      #ifdef USE_SVG
        addMenuItem (viewMenu, "Show SVG", this, SLOT(showSvg ()));
      #endif
      #ifdef USE_QDEMO
         addMenuItem (viewMenu, "Show &Game Board", this, SLOT(showGameBoard ()));
         addMenuItem (viewMenu, "Show &Table Model", this, SLOT(showTableModel ()));
         addMenuItem (viewMenu, "Show Tree &Model", this, SLOT(showTreeModel ()));
         addMenuItem (viewMenu, "Show &XML Tree", this, SLOT(showXmlTree ()));
      #endif
      #ifdef USE_INVENTOR
        addMenuItem (viewMenu, "Show Open &Inventor", this, SLOT(showOpenInventor ()));
      #endif
   #endif

   ADD_SHORTCUT (prevTab, "Alt+Left");
   ADD_SHORTCUT (nextTab, "Alt+Right");

   ADD_SHORTCUT (firstTab, "Alt+Home");
   ADD_SHORTCUT (lastTab,  "Alt+End");

   ADD_SHORTCUT (leftWin,  "Meta+Left");
   ADD_SHORTCUT (rightWin, "Meta+Right");

   ADD_SHORTCUT (moveToLeftWin, "Ctrl+[");
   ADD_SHORTCUT (moveToRightWin, "Ctrl+]");

   ADD_SHORTCUT (hideRightWin, "Ctrl+;");
   ADD_SHORTCUT (showRightWin, "Ctrl+'");

   /* Run Menu */

   runMenu = menuBar()->addMenu ("&Run");

   #ifdef USE_CMM
      addMenuItem (runMenu, "runImport", this, SLOT (runImport ()));
      addMenuItem (runMenu, "runCode", this, SLOT (runCode ()));
      addMenuItem (runMenu, "runBasic", this, SLOT (runBasic ()), "F6");
      addMenuItem (runMenu, "C--", this, SLOT (runCmm ()), "F7");
      addMenuItem (runMenu, "C-- to Python", this, SLOT (runCmmToPy ()), "F8");
      addMenuItem (runMenu, "C-- to C", this, SLOT (runCmmToC ()), "F9");
      addMenuItem (runMenu, "LLVM IR", this, SLOT (runLlvmIR ()),  "F11");
      addMenuItem (runMenu, "Asm Jit", this, SLOT (runAsmJit ()),  "");
      addMenuItem (runMenu, "NASM", this, SLOT (runNasm ()),  "F12");
      runMenu->addSeparator ();
   #endif

   #ifdef USE_GRAM
      addMenuItem (runMenu, "Grammar", this, SLOT (runGrammar ()));
   #endif

   #ifdef USE_GCC_PLUGIN
      addMenuItem (runMenu, "GCC Plugin", this, SLOT (runGccPlugin()));
   #endif

   runMenu->addSeparator ();

   #ifdef USE_CLANG_COMPLETION
      addMenuItem (runMenu, "Clang Completion", this, SLOT (runClangCompletion ()));
   #endif

   #ifdef USE_LIBCLANG_COMPLETION
      addMenuItem (runMenu, "LibClang Completion", this, SLOT (runLibClangCompletion ()));
   #endif

   #ifdef USE_CLANG_AST
      addMenuItem (runMenu, "&Declarations (from C++ clang)", this, SLOT (showClangDecl ()));
   #endif

   #ifdef USE_LIBCLANG
      addMenuItem (runMenu, "Declarations (from C libclang)", this, SLOT (showLibClangDecl ()));
   #endif

   #ifdef USE_LIBTOOLING
      addMenuItem (runMenu, "Declarations (from C++ libtooling)", this, SLOT (showLibToolingDecl ()));
   #endif

   #ifdef USE_CLANG_IMPORT
      // addMenuItem (runMenu, "Clang Used Declarations", this, SLOT (runClangUsedDeclarations ()));
   #endif

   #ifdef USE_LIBCLANG
      addMenuItem (runMenu, "LibClang Used Declarations", this, SLOT (runLibClangUsedDeclarations ()), "F5", "libClangUsedDecl in clang-libclang.cc");
   #endif

   runMenu->addSeparator ();

   #ifdef USE_JIT
      addMenuItem (runMenu, "&Interpreter (clang JIT)", this, SLOT (runClangJit ()), "F10");
   #endif

   #ifdef USE_JIT_NEW
      addMenuItem (runMenu, "&Interpreter (clang JIT new)", this, SLOT (runClangJitNew ()));
   #endif

   #ifdef USE_COMPILER
      addMenuItem (runMenu, "&Compiler (clang)", this, SLOT (runClangCompiler ()));
   #endif

   #ifdef USE_DEBUGGER
      addMenuItem (runMenu, "&Debugger (LLDB)", this, SLOT (runLldbDebugger() ()));
   #endif

   runMenu->addSeparator ();

   addMenuItem (runMenu, "Compile and Run Dynamic &Library", this, SLOT (compileDynamicLibrary ()));

   addMenuItem (runMenu, "&Assembler (command line)", this, SLOT (runCommandLineAssembler ()), "Shift+F12");

   addMenuItem (runMenu, "&Compiler (command line)", this, SLOT (runCommandLineCompiler ()), "Shift+F7");

   addMenuItem (runMenu, "&Debugger (command line)", this, SLOT (runCommandLineDebugger ()));

   runMenu->addSeparator ();

   #ifdef USE_SCRIPT
      addMenuItem (runMenu, "&Java Script", this, SLOT (runJS ()));
   #endif

   addMenuItem (runMenu, "&Python", this, SLOT (runPython ()), "Shift+F9");
   addMenuItem (runMenu, "&Shell", this, SLOT (runShell ()));

   /* Demo Menu */

   demoMenu = menuBar()->addMenu ("&Demo");
   #if QT_VERSION >= 0x050100
   demoMenu->setToolTipsVisible (true);
   #endif

   /* Examples Menu */

   examplesMenu = menuBar()->addMenu ("&Examples");
   {
      QByteArray examples_env = qgetenv ("QEDIT_EXAMPLES");
      QString examples_dir = examples_env.isEmpty ()
            ? QString ("/extras/examples")
            : QString::fromLocal8Bit (examples_env.constData ());
      QDir examples (examples_dir);
      if (examples.exists ())
      {
         QStringList files = examples.entryList (QStringList () << "*.c", QDir::Files, QDir::Name);
         int cnt = files.size ();
         for (int inx = 0; inx < cnt; inx ++)
            addExample (examples.absoluteFilePath (files [inx]));
         if (cnt > 0)
            examplesMenu->addSeparator ();
      }
      addMenuItem (examplesMenu, "Compile and Run Current File (tcc)",
                   this, SLOT (runCurrentFile ()), "F5");
   }

   /* Tabs Menu */

   tabsMenu = menuBar()->addMenu ("&Tabs");

   /* Jump Menu */

   jumpMenu = menuBar()->addMenu ("&Jump");

   /* layout */

   left_tools = new QTabWidget (this);
   left_tools->setTabPosition (QTabWidget::West);

   right_tools = new QTabWidget (this);
   right_tools->setTabPosition (QTabWidget::East);

   tabs = new QTabWidget (this);
   second_tabs = new QTabWidget (this);
   info = new Info (this);

   find_box = new FindBox (this);
   line_box = new GoToLineBox (this);

   tabs_splitter = new QSplitter (this);
   tabs_splitter->addWidget (tabs);
   tabs_splitter->addWidget (second_tabs);

   middle_widget = new QWidget (this);
   middle_layout = new QVBoxLayout (middle_widget);

   middle_layout->addWidget (tabs_splitter);
   middle_layout->addWidget (find_box);
   middle_layout->addWidget (line_box);

   tabs_splitter->setSizePolicy (QSizePolicy::Preferred, QSizePolicy::Expanding);
   find_box->setSizePolicy (QSizePolicy::Preferred, QSizePolicy::Fixed);
   line_box->setSizePolicy (QSizePolicy::Preferred, QSizePolicy::Fixed);

   hsplitter = new QSplitter (this);
   hsplitter->addWidget (left_tools);
   hsplitter->addWidget (middle_widget);
   hsplitter->addWidget (right_tools);

   vsplitter = new QSplitter (this);
   vsplitter->setOrientation (Qt::Vertical);
   vsplitter->addWidget (hsplitter);
   vsplitter->addWidget (info);

   setCentralWidget (vsplitter);

   hsplitter->setStretchFactor (0, 1);
   hsplitter->setStretchFactor (1, 4);
   hsplitter->setStretchFactor (2, 1);

   vsplitter->setStretchFactor (0, 4);
   vsplitter->setStretchFactor (1, 1);

   /* tools */

   project = new Tree (this);
   classes = new Tree (this);
   tree = new Tree (this);
   input = new Tree (this);
   variables = new Tree (this);
   navigator = new Navigator (this, left_tools, tabs);

   bookmarks = new Bookmarks (this, left_tools, tabs);
   documents = new Documents (this, left_tools, tabs);
   structure = new Structure (this, left_tools, tabs);

   memo = new Memo (this);
   references = new References (this);

   prop = new PropertyTable (this);

   class_box = new TreeBox (this, classes);
   variable_box = new TreeBox (this, variables);

   /* left tools */

   addTool (left_tools, project,      "Project",    "P", "project-development");
   addTool (left_tools, class_box,    "Classes",    "C", "code-class");
   addTool (left_tools, navigator,    "Navigator",  "N", "view-form-table");
   addTool (left_tools, tree,         "Tree",       "T", "view-list-tree");
   addTool (left_tools, input,        "Input",      "I", "view-list-icons");
   addTool (left_tools, variable_box, "Variables",  "V", "view-list-details");

   #ifdef USE_FILES
      file_view = new FileView (this);
      addTool (left_tools, file_view, "Files", "F", "folder");
   #endif

   #ifdef USE_FILE_MANAGER
      FileManager * fmg = new FileManager(this);
      addView ("Manager", fmg);

      FileWorkspaceView * t = new FileWorkspaceView ("/", true, this);
      // connect(t, &FileWorkspaceView::open_file, this, &Window::open_file_at);
      // connect(t, &FileWorkspaceView::select_workspace, this, &Window::set_workspace);
      addTool (left_tools, t, "File Tree");
   #endif

   #ifdef USE_GREP
      grep_view = new GrepView (this);
      addTool (left_tools, grep_view, "Grep", "G", "system-search");
   #endif

   #ifdef USE_LIBSSH
      SshView * ssh_view = new SshView (this);
      addTool (left_tools, ssh_view, "Remote", "Q", "network");
   #endif

   addTool (left_tools, documents, "Documents", "D", "document-multiple");
   addTool (left_tools, bookmarks, "Bookmarks", "B", "bookmarks");
   addTool (left_tools, structure, "Structure", "S", "edit-copy");

   /* right tools */

   tabsMenu->addSeparator ();
   jumpMenu->addSeparator ();

   addTool (right_tools, prop, "Properties (&L)", "L", "document-properties");
   addTool (right_tools, memo, "Memo", "M", "help-about");
   addTool (right_tools, references, "References", "R", "documentation");

   /* editor tabs */

   empty_edit = NULL;
   // empty_edit = new QTextEdit (this);
   // tabs->addTab (empty_edit, "");

   #ifdef USE_AREA
      area = new AreaWidget (this);
      scene = area->getScene ();
      addToolButtons(area->getToolPage ());
      tabs->addTab (area, "Area");
   #endif

   #ifdef USE_BUILDER
      tabs->addTab (new BuilderWidget (this), "Builder");
   #endif

   #ifdef USE_INVENTOR
      inventorScene (tree, tabs, prop);
   #endif

   #ifdef USE_HTML
      HtmlView * w = new HtmlView (this, statusBar());
      addView ("Html", w);
      w->load (QUrl ("http://doc.qt.io/qt-4.8/index.html"));
   #endif

   #ifdef USE_DBUS
      new Receiver (this, info);
   #endif

   #ifdef USE_JS
      JsEdit * e = new JsEdit (this, tree, info);
      addView ("Java Script", e);
      // addMenuItem (viewMenu, "Execute JS", e, SLOT (executeJS ()));
   #endif

   #ifdef USE_SOCKET
      new SocketReceiver (this, 1234, info);
      #ifdef USE_HTML
         HtmlView * w2 = new HtmlView (this, statusBar());
         addView ("Socket", w2);
         w2->load (QUrl ("http://localhost:1234"));
      #endif
   #endif

   second_tabs->hide ();
   setMinimumSize (640, 480);
   statusBar()->showMessage (QString ("Qt ") + qVersion());

   /*
   variables->openNote ("abc");
   variables->openNote ("def");
   variables->closeNote ();
   variables->closeNote ();
   */
}

Window::~Window()
{
}

void Window::removeEmptyEditor ()
{
   int inx = tabs->indexOf (empty_edit);
   if (inx >= 0)
      tabs->removeTab (inx);
}

void Window::refreshBookmarks ()
{
   bookmarks->refreshBookmarks ();
}

void Window::openIDE (QString fileName, int line, int col)
{
     info->goToKDevelop (fileName, line, col);
}

/*
void Window::addInfoText (const char * txt, int len)
{
   info->addText (txt, len);
}
*/

void Window::showStatus (QString text)
{
   statusBar ()->showMessage (text);
}

/* ---------------------------------------------------------------------- */

ShowTab::ShowTab (Window * p_win, QWidget * p_tab) :
  QObject (p_win),
  win (p_win),
  one_tab (p_tab)
{
}

ShowTab::~ShowTab ()
{
    // cout << "DELETING ShowTab" << endl;
}

void ShowTab::select ()
{
   QWidget * above = one_tab->parentWidget ();
   while (above != nullptr && dynamic_cast <QTabWidget *> (above) == nullptr)
   {
       above = above->parentWidget ();
   }

   QTabWidget * tabs = dynamic_cast <QTabWidget *> (above);
   if (tabs != nullptr)
   {
      tabs->setCurrentWidget (one_tab);
      one_tab->setVisible (true);
      one_tab->setFocus ();
   }
}

void ShowTab::jump ()
{
   select ();
   Tree * one_tree = dynamic_cast <Tree *> (one_tab);
   if (one_tree != nullptr)
   {
        Edit * edit = win->getEditor ();
        if (edit != nullptr)
        {
            int fileInx = edit->getFileIndex ();
            QTextCursor cursor = edit->textCursor ();
            int line = cursor.blockNumber () + 1;
            int column = cursor.columnNumber () + 1;
            one_tree->lookup (fileInx, line, column);
        }
   }
}

/* ---------------------------------------------------------------------- */

void Window::addTool (QTabWidget * tool_tab, QWidget * widget, QString title, QString shortcut, QString icon_name, bool add_jump)
{
   int inx = tool_tab->addTab (widget, title);
   tool_tab->widget(inx)->setProperty ("tab_widget", true);
   ShowTab * helper = nullptr;

   {
      QMenu * menu = tabsMenu;

      if (title.indexOf ('&') < 0 && title.startsWith(shortcut))
         title = "&" + title;

      QAction * action = new QAction (title, this);
      helper = new ShowTab (this, widget); // this window is owner of helper
      connect (action, SIGNAL (triggered ()), helper, SLOT (select ()));

      if (shortcut != "")
      {
          action->setShortcut ("Meta+" + shortcut);
          action->setShortcutContext (Qt::ApplicationShortcut);
      }

      if (icon_name != "")
      {
          QIcon icon = findIcon (icon_name.toStdString ());
          action->setIcon (icon);
          tool_tab->setTabIcon (inx, icon);
      }

      menu->addAction (action);
   }

   Tree * one_tree = dynamic_cast <Tree *> (widget);
   if (one_tree == nullptr)
   {
       TreeBox * box = dynamic_cast <TreeBox *> (widget);
       if (box != nullptr)
          one_tree = box->tree;
   }

   if (one_tree != nullptr)
   {
       QMenu * menu = jumpMenu;
       QAction * action = new QAction (title, this);
       connect (action, SIGNAL (triggered ()), helper, SLOT (jump ()));

       if (icon_name != "")
       {
           action->setShortcut ("Meta+Ctrl+" + shortcut);
           action->setShortcutContext (Qt::ApplicationShortcut);
       }

       if (icon_name != "")
       {
           QIcon icon = findIcon (icon_name.toStdString ());
           action->setIcon (icon);
           tool_tab->setTabIcon (inx, icon);
       }

       menu->addAction (action);
    }
}

/* ---------------------------------------------------------------------- */

void Window::prevTab ()
{
   QTabWidget * t = getTabWidget ();
   if (t != nullptr)
   {
       int inx = t->currentIndex ();
       if (inx > 0)
          t->setCurrentIndex (inx-1);
   }
}

void Window::nextTab ()
{
   QTabWidget * t = getTabWidget ();
   if (t != nullptr)
   {
       int inx = t->currentIndex ();
       if (inx < t->count ())
          t->setCurrentIndex (inx+1);
   }
}

void Window::firstTab ()
{
   QTabWidget * t = getTabWidget ();
   if (t != nullptr)
       t->setCurrentIndex (0);
}

void Window::lastTab ()
{
   QTabWidget * t = getTabWidget ();
   if (t != nullptr)
       t->setCurrentIndex (t->count () - 1);
}

/* ---------------------------------------------------------------------- */

void Window::leftWin ()
{
   QWidget * w = tabs->currentWidget ();
   if (w != nullptr)
      w->setFocus ();
}

void Window::rightWin ()
{
   QWidget * w = second_tabs->currentWidget ();
   if (w != nullptr)
      w->setFocus ();
}

void Window::moveToWin (QTabWidget * source, QTabWidget * target)
{
   int inx = source->currentIndex ();
   if (inx >= 0)
   {
      QString text = source->tabText (inx);
      QWidget *widget = source->widget (inx);
      source->removeTab (inx);
      inx = target->addTab (widget, text);
      target->setCurrentIndex (inx);
      if (! target->isVisible())
          target->show ();
      widget->setFocus ();
   }
}

void Window::moveToLeftWin ()
{
   moveToWin (second_tabs, tabs);
}

void Window::moveToRightWin ()
{
   moveToWin (tabs, second_tabs);
}

void Window::showRightWin ()
{
   second_tabs->setVisible (true);
}

void Window::hideRightWin ()
{
   second_tabs->setVisible (false);
}

/* ---------------------------------------------------------------------- */

void Window::readFile (Edit * edit, QString fileName)
{
   QFile f (fileName);
   if (f.open (QFile::ReadOnly))
   {
      QByteArray code = f.readAll ();
      edit->setPlainText (code);
   }
   else
   {
      // QMessageBox::warning (NULL, "Open File Error", "Cannot read file: " + fileName);
   }
}

#ifdef USE_KTEXT

QTextEdit * Window::openEditor (QString fileName1, int line, int col)
{
   KTextEditor::Editor * editor = KTextEditor::Editor::instance();
   KTextEditor::Document * m_doc = editor->createDocument(0);
   KTextEditor::View * m_view = qobject_cast<KTextEditor::View*>(m_doc->createView(this));

   QFileInfo fi (fileName1);
   tabs->addTab (m_view, fi.fileName ());
   tabs->setCurrentWidget (m_view);

   return dynamic_cast <QTextEdit *> (editor) ;
}

#else

Edit * Window::openEditor (QString fileName1, int line, int col)
{

   Edit * edit = NULL;
   QFileInfo fi (fileName1);
   QString fileName2 = fi.absoluteFilePath();
   // string fileName3 = fileName2.toStdString ();

   if (sourceEditors.contains (fileName2))
   {
      edit = sourceEditors [fileName2];
      // edit = sourceEditors.get (fileName3);
   }
   else
   {
      edit = new Edit (this);
      edit->setToolTip (fileName2);
      edit->setFileName (fileName2);
      // edit->setProperty ("fileName", fileName);
      edit->findBox = find_box;
      edit->lineBox = line_box;
      tabs->addTab (edit, fi.fileName ());

      sourceEditors [fileName2] = edit;
      // sourceEditors.store (fileName3, edit);

      readFile (edit, fileName2);
   }
   cout << "openEditor " << fileName1.toStdString () << endl;
   tabs->setCurrentWidget (edit);
   if (line != 0)
   {
       // edit->select (line, col);
       edit->selectLine (line);
   }
   return edit;
}
#endif

void Window::showResult (string fileName)
{
    openEditor (QString::fromStdString (fileName));
    reloadFile ();
}

void Window::showEditor (TreeItem * node)
{
   QString fileName = str (recallFileName (node->src_file));
   if (fileName != "")
       openEditor (fileName, node->src_line, node->src_col);
}

void Window::openFile ()
{
   QString fileName = QFileDialog::getOpenFileName (this, "Open file");
   if (fileName != "")
      openEditor (fileName);
}

/* ---------------------------------------------------------------------- */

QTabWidget * Window::getTabWidget ()
{
   QWidget * widget = focusWidget ();
   while (widget != nullptr && widget != tabs && widget != second_tabs)
      widget = widget->parentWidget ();

   QTabWidget * result = dynamic_cast < QTabWidget * > (widget);
   if (result == nullptr)
      result = tabs;

   return result;
}

Edit * Window::getEditor ()
{
   QTabWidget * current_tabs = getTabWidget ();

   Edit * edit = nullptr;
   if (current_tabs != nullptr)
      edit = dynamic_cast < Edit * > (current_tabs->currentWidget ());

   // cout << "FOCUS " << focusWidget()->metaObject()->className () << endl;
   // cout << "ACTIVE " << qApp->activeWindow()->metaObject()->className () << endl;
   // if (edit != nullptr) cout << "EDITOR " << edit->getFileName () << endl;

    return edit;
}

QWidget * Window::getCurrentTab ()
{
   QWidget * widget = nullptr;
   QTabWidget * current_tabs = getTabWidget ();
   if (current_tabs != nullptr)
      widget = current_tabs->currentWidget ();
   return widget;
}

QString Window::getEditorFileName (Edit * edit)
{
   QString result = "";
   if (edit != NULL)
      result = edit->getFileName ();
      // result = edit->property ("fileName").toString ();
   return result;
}

QString Window::getCurrentFileName ()
{
   Edit * edit = getEditor ();
   return getEditorFileName (edit);
}

QString Window::getCurrentText ()
{
   QString result = "";
   Edit * edit = getEditor ();
   if (edit != NULL)
      result = edit->toPlainText ();
   return result;
}

void selectLine (Edit * edit, int line, int column = 0)
{
   if (edit != NULL && line > 0)
   {
       QTextCursor cursor = edit->textCursor ();

       cursor.movePosition (QTextCursor::Start);
       cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::MoveAnchor, line-1);

       if (column > 0)
       {
          cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::MoveAnchor, column-1);

          // select to the end of line
          cursor.movePosition (QTextCursor::QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
       }
       else
       {
          // select line
          cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::KeepAnchor, 1);
       }

       edit->setTextCursor (cursor);
       edit->ensureCursorVisible ();
   }
}

/* ---------------------------------------------------------------------- */

void Window::findInFiles ()
{
    #ifdef USE_GREP
       left_tools->setCurrentWidget (grep_view);
       new GrepDialog (grep_view);
    #endif
}

/* ---------------------------------------------------------------------- */

void Window::treeLookup (int fileInx, int line, int column)
{
   tree->lookup (fileInx, line, column);
}

void Window::jumpToObject (QString name)
{
    #ifdef USE_CMM
    CodeTreeItem * node = findItem (tree, editor_scope, name);
    if (node != nullptr)
    {
        tree->displayItem (node);
        showEditor (node);
        showProperties (node);
    }
    #endif
}

void Window::showObjectProperties (QString name)
{
    #ifdef USE_CMM
    CodeTreeItem * node = findItem (tree, editor_scope, name);
    if (node != nullptr)
    {
        showProperties (node);
    }
    #endif
}

void Window::showProperties (TreeItem * item)
{
   // cout << "WINDOW DISPLAY PROPERTIES" << endl;
   prop->showProperties (item);
}

void Window::showMemo (QString name)
{
    #ifdef USE_CMM
    showMemo (name);
    #endif
}

void Window::showReferences (QString name)
{
    references->showReferences (name, name);
}

/* ---------------------------------------------------------------------- */

void Window::showDesigner ()
{
   #ifdef USE_DESIGNER
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         QString name = "libconnectionplugin.so";
         QString source_dir = "qdesigner";
         QString plugin_dir = "qdesigner/_output/plugins";
         QString target_dir = plugin_dir + QDir::separator() + "designer";
         QString source = source_dir + QDir::separator() + name;
         QString target = target_dir + QDir::separator() + name;
         if ( ! QFile (target).exists ())
            if (QFile (source).exists ())
            {
               QDir(".").mkpath (target_dir);
               QFile::copy (source, target);
            }

         QProcessEnvironment env = QProcessEnvironment::systemEnvironment ();
         env.insert ("QT_PLUGIN_PATH", plugin_dir);

         QStringList args (fileName);

         // QProcess proc (this);
         // proc.start ("designer-qt5", args);
         QProcess * proc = new QProcess (this);
         proc->setProcessEnvironment (env);
         #if QT_VERSION < 0x060000
            #ifdef USE_DEBIAN9
               proc->start ("/usr/lib/i386-linux-gnu/qt5/bin/designer", args);
            #else
               proc->start ("designer-qt5", args);
            #endif
         #else
            proc->start ("designer6", args);
         #endif
      }
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::showLocalDesigner ()
{
   #ifdef USE_DESIGNER
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
          displayUiDesigner (this, fileName);
      }
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::loadUI (QString fileName)
{
   #ifdef USE_UI_VIEW
      QFileInfo fi (fileName);
      fileName = fi.absoluteFilePath ();

      QWidget * form = NULL;

      #ifdef USE_UI_LOADER
         form = load_ui (fileName);
         addView ("UI " + fi.fileName (), form);
      #endif

      #ifdef USE_FORM_BUILDER
         form = load_form (fileName);
         addView ("FORM " + fi.fileName (), form);
      #endif

      displayQtWidgets (classes, form);
   #endif
}

void Window::showUI ()
{
   #ifdef USE_UI_VIEW
      QString fileName = getCurrentFileName ();
      if (fileName != "")
         loadUI (fileName);
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::showQtClasses ()
{
   variables->clear ();
   #ifdef USE_UI_LOADER
      displayQtClasses (variables);
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::showQtObject ()
{
   #ifdef USE_UI_VIEW
   #ifdef USE_CMM
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         QWidget * widget = qt_load_lexer (fileName);
         if (widget != nullptr)
         {
            // QFileInfo fi (fileName);
            // addView ("CODE " + fi.fileName (), widget);
            widget->show ();

            displayQtWidgets (classes, widget);
            classes->showTab ();
         }
      }
   #endif
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::showCmmQt ()
{
   #ifdef USE_UI_LOADER
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         try
         {
            QWidget * widget = qt_load_cmm (fileName);
            if (widget != nullptr)
               widget->show ();
         }
         catch (LexerException e)
         {
         }
      }
   #endif
}

/* ---------------------------------------------------------------------- */

#ifdef USE_SYMBOLS
void Window::showLibraries ()
{
   variables->clear ();
   TreeItem * branch = nullptr;

   branch = new TreeItem (variables, "libraries");
   libraries (branch);

   /*
   branch = new TreeItem (variables, "bfd symbols");
   read_bfd_symbols (QCoreApplication::applicationFilePath().toStdString (), branch);

   branch = new TreeItem (variables, "nm symbols");
   read_nm_symbols (branch);
   */

   // variables->expandAll ();
   variables->showTab ();
}
#else
void Window::showLibraries () { } /* cecko: slot (moc) i bez symbols.cc */
#endif

/* ---------------------------------------------------------------------- */

void Window::processGrammar (string file_name)
{
   #ifdef USE_GRAM
      classes->clear ();
      tree->clear ();

      GramEnv * env = new GramEnv;
      env->inp_name = file_name;
      env->no_output = true;

      int err_code = 0;
      try
      {
         env->process_grammar ();
         #ifdef USE_CMM
            displayGrammar (classes, env);
         #endif
         classes->showTab ();
      }
      catch (IOException & e)
      {
         show_error (e.getMessage (), e.getFilename (), e.getLine (), e.getColumn ());
         err_code = 1;
      }
      catch (std::exception & e)
      {
         show_error (e.what ());
         err_code = 1;
      }
      catch (...)
      {
         show_error ("unknown exception");
         err_code = 1;
      }
   #endif // USE_GRAM
}

void Window::runGrammar ()
{
   #ifdef USE_GRAM
      QString fileName = getCurrentFileName ();
      if (fileName != "")
         processGrammar (fileName.toStdString ());
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::runCode ()
{
#ifdef USE_CMM
    string fileName = getCurrentFileName ().toStdString ();
    if (fileName != "")
    {
       clearTabs ();

       CmmErrorGuard guard;
       if (setjmp (error_jump) != 0)
       {
          showCompilerError (info, getEditor ());
          return;
       }
       left_tools->setCurrentWidget (classes);
       right_tools->setCurrentWidget (prop);

       string outputFileName = "../_output/_output.cpp";

       // CmmParser parser;
       // CmmCompiler parser;
       // CmmInitCompiler parser;
       // CmmImportCompiler parser;
       CmmImportCompiler parser;
       // CmmExtCompiler parser;

       /*
       string opt_file_name;
       option_file_name (fileName, opt_file_name);

       string linker_options;
       if (file_exists (opt_file_name))
           read_options (opt_file_name, parser, linker_options);
       */

       parser.opt.tolerateIncludes = true;
       parser.open (fileName);
       parser.nextToken ();

       CmmDeclSect * decl_list = nullptr;
       {
          parser.parse_global_declarations ();
          parser.stack_pop ();
          decl_list = parser.global_declarations;

       }


       ToCpp product;
       // ToInitCpp product;
       // ToQtCpp product;
       product.open (outputFileName);
       output_init (&product);
       product.send_program (decl_list);
       output_finish (&product);
       product.close ();
       product.store ();

       showResult (outputFileName);

       cout << "size " << parser.global_scope->registered_list.size () << endl;
       showTabs (parser);
    }
#endif // USE_CMM
}

/* ---------------------------------------------------------------------- */

void Window::runImport ()
{
#ifdef USE_CMM
    string fileName = getCurrentFileName ().toStdString ();
    if (fileName != "")
    {
       clearTabs ();

       CmmErrorGuard guard;
       if (setjmp (error_jump) != 0)
       {
          showCompilerError (info, getEditor ());
          return;
       }
       left_tools->setCurrentWidget (classes);
       right_tools->setCurrentWidget (prop);

       // string inputFileName = "../gccplugin/_output/output-qt5.cpp";
       string outputFileName = "../_output/_output.cpp";

       CodeImport parser;

       parser.opt.tolerateIncludes = true;
       parser.open (fileName);
       parser.nextToken ();

       CmmDeclSect * decl_list = nullptr;
       {
          parser.parse_global_declarations ();
          parser.stack_pop ();
          decl_list = parser.global_declarations;
       }


       ToCpp product;
       // ToInitCpp product;
       // ToQtCpp product;
       product.open (outputFileName);
       output_init (&product);
       product.send_program (decl_list);
       output_finish (&product);
       product.close ();
       product.store ();

       showResult (product.getFileName ());

       showTabs (parser);
    }
#endif // USE_CMM
}

/* ---------------------------------------------------------------------- */

void Window::runBasic ()
{
#if 0 /* qt-headers: interpreter (basic.cc) removed, only the pasm backend is left */
    /* cecko: interpret basic.cc (cmm.bin --basic), vystup programu na stdout */
    Edit * edit = getEditor ();
    string fileName = getCurrentFileName ().toStdString ();
    if (fileName != "")
    {
       clearTabs ();
       left_tools->setCurrentWidget (classes);
       right_tools->setCurrentWidget (prop);

       CmmErrorGuard guard;
       if (setjmp (error_jump) != 0)
       {
          showCompilerError (info, edit);
          return;
       }

       string sys_dir = cecko_sys_dir ();
       CmmInitCompiler parser;
       CmmDeclSect * decl_list = cecko_parse (&parser, fileName, sys_dir);
       long long result = basic_run (decl_list, sys_dir);
       info->append ("basic: main returned " + QString::number (result));

       showTabs (parser);
    }
#endif // USE_CMM
}

/* ---------------------------------------------------------------------- */

void Window::clearTabs ()
{
    project->clear ();
    classes->clear ();
    tree->clear ();
    input->clear ();
    variables->clear ();
    prop->clearTable ();
    info->clear ();
}

#ifdef USE_CMM
void Window::showTabs (CmmCompiler & parser)
{
   editor_scope = parser.global_scope;

   // variables->showVariables (editor_scope);

   // if (decl_list != nullptr) // !?
   // {
      left_tools->setCurrentWidget (classes);
      displayClasses (classes, parser.global_scope);

      left_tools->setCurrentWidget (tree);
      displayCode (tree, &parser);

      left_tools->setCurrentWidget (classes);
   // }
}
#endif

/* ---------------------------------------------------------------------- */

#if 0 /* qt-headers: Qt owner-block generators (c2cpp-qt.cc, c2py-qt.cc) removed */
/* ToQtCpp and ToQtPy are in ../cmm (c2cpp-qt.cc, c2py-qt.cc); qview adds the marks
   of usages in the output view */
class ViewQtCpp : public ToQtCpp
{
public:
   void markUsage (CmmDecl * decl) override { output_mark_usage (this, decl); }
};

class ViewQtPy : public ToQtPy
{
public:
   void markUsage (CmmDecl * decl) override { output_mark_usage (this, decl); }
};
#endif

void Window::runCmm ()
{
   #ifdef USE_CMM
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         info->append ("run Cmm " + str (fileName));

         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         {
            CmmDeclSect * decl_list = nullptr;

            // CmmParser parser;
            // CmmCompiler parser;
            // CmmInitCompiler parser;
            // CmmImportCompiler parser;
            CmmImportCompiler parser;

            #ifdef USE_QT_IMPORT
               parser.foreign_qt_classes ();   // qt-import.cc: tridy Qt z QMetaObject
            #endif

            #ifdef USE_CLANG_IMPORT
            {
               cout << "CLANG IMPORT" << endl;
               string import_file_name = "../input/test/header.cc"; // !?
               string_list import_options = file_options (import_file_name);
               import_options.insert (import_options.begin (), import_file_name);
               parser.import_clang_classes (import_options);
               cout << "END OF CLANG IMPORT" << endl;
            }
            #endif

            #ifdef USE_LIBCLANG_IMPORT
            {
               cout << "LIBCLANG IMPORT" << endl;
               // if (hasSuffix (fileName, ".cc")) // !?
               //    string import_file_name = fileName;
               string import_file_name = "../input/test/header.cc"; // !? cc ... C++
               string_list import_options = file_options (import_file_name);
               parser.import_libclang_classes (import_file_name, import_options);
               cout << "END OF LIBCLANG IMPORT" << endl;
            }
            #endif

            #if 0
               #ifdef USE_LLDB_IMPORT
                  lldb::SBDebugger::Initialize(); // important
                  parser.import_lldb_classes (progName);
               #endif
            #endif

            #if 0
            while (parser.display.size () > 1)
            {
                cout << "REMOVE " <<  parser.display.top()->item_qual << endl;
                parser.display.pop ();
            }
            #endif

            parser.global_declarations = new CmmDeclSect;
            // cout << "point 0.1" << endl;
            parser.opt.tolerateIncludes = true;
            parser.open (fileName);
            // read_options (parser);
            parser.nextToken ();

            // TInputItem * start = nullptr;
            // if (show_func != nullptr) start = parser.mark ();

            decl_list = parser.parse_declaration_list ();
            parser.stack_pop ();
            editor_scope = parser.global_scope;
            // cout << "point 0.2" << endl;

            #if 0
            {
               // parser.rewind (start);
               parser.close ();
               parser.open (fileName);
               parser.nextToken ();

               input->clear ();
               while (!parser.isEof ())
               {
                   TreeItem * node = new TreeItem (input);
                   string text = parser.tokenTxt;
                   node->setText (0, str (text));
                   node->src_file = parser.getTokenFileInx ();
                   node->src_line = parser.getTokenLine ();
                   node->src_col  = parser.getTokenCol ();
                   parser.nextToken ();
               }
            }
            #endif

            #if 0 /* qt-headers: ToQtCpp (c2cpp-qt.cc) removed */
            if (hasSuffix (fileName, ".t")) // !?
            {
               // ToCpp product;
               // ToInitCpp product;
               ViewQtCpp product;
               product.open ("../_output/_output.cpp");
               output_init (&product);
               // product.send_declaration_list (decl_list);
               product.send_program (decl_list);
               output_finish (&product);
               product.close ();
               product.store ();
               showResult (product.getFileName ());
            }
            #endif

            showTabs (parser);
         }
      }
   #endif // USE_CMM
}


void Window::runCmmToPy ()
{
   #if 0 /* qt-headers: Python generator (c2py.cc) removed */
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         {
            CmmDeclSect * decl_list = nullptr;
            CmmImportCompiler parser;

            #ifdef USE_QT_IMPORT
               parser.foreign_qt_classes ();   // qt-import.cc: tridy Qt z QMetaObject
            #endif

            parser.open (fileName);
            parser.nextToken ();
            decl_list = parser.parse_declaration_list ();

            #if QT_VERSION >= 0x050400
            {
                // ToPy product;
                // ToInitPy product;
                ViewQtPy product;
                product.open ("../_output/_output.py");
                output_init (&product);
                // product.send_declaration_list (decl_list);
                product.send_program (decl_list);
                output_finish (&product);
                product.close ();
                product.store ();

                showTabs (parser);
                showResult (product.getFileName ());
            }
            #endif

         }
      }
   #endif // USE_CMM
}

void Window::runCmmToC ()
{
   #if 0 /* qt-headers: C generator (c2c.cc) removed */
      /* cecko: c2c.cc (cmm.bin --c), vystup ../_output/_output.c */
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         string sys_dir = cecko_sys_dir ();
         CmmInitCompiler parser;
         CmmDeclSect * decl_list = cecko_parse (&parser, fileName, sys_dir);
         editor_scope = parser.global_scope; // necessary for showTabs

         ToC product;
         product.system_dirs.add (sys_dir);
         product.open ("../_output/_output.c");
         output_init (&product);
         product.send_program (decl_list);
         output_finish (&product);
         product.close ();
         product.store ();

         showTabs (parser);
         showResult (product.getFileName ());
      }
   #endif // USE_CMM
}

void Window::runLlvmIR ()
{
   #ifdef USE_CMM
   #ifdef USE_INSTRUCTIONS
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         {
            CmmInitCompiler parser;
            parser.open (fileName);
            parser.nextToken ();

            CmmDeclSect * decl_list = parser.parse_declaration_list ();
            editor_scope = parser.global_scope; // necessary for showTabs

            instruction_test (editor_scope, decl_list);

            showTabs (parser);
         }
      }
   #endif // USE_INSTRUCTIONS
   #endif // USE_CMM
}

void Window::runAsmJit ()
{
   #ifdef USE_CMM
   #ifdef USE_ASM_JIT
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         {
            CmmInitCompiler parser;
            parser.open (fileName);
            parser.nextToken ();

            CmmDeclSect * decl_list = parser.parse_declaration_list ();
            editor_scope = parser.global_scope; // necessary for showTabs

            asm_jit_test (decl_list);

            showTabs (parser);
         }
      }
   #endif // USE_ASM_JIT
   #endif // USE_CMM
}

void Window::runNasm ()
{
   #ifdef USE_CMM
      /* cmm.bin --pasm (instr-pasm.cc), vystup ../_output/_output.asm */
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         clearTabs ();

         CmmErrorGuard guard;
         if (setjmp (error_jump) != 0)
         {
            showCompilerError (info, edit);
            return;
         }

         string sys_dir = cecko_sys_dir ();
         CmmInitCompiler parser;
         CmmDeclSect * decl_list = cecko_parse (&parser, fileName, sys_dir);
         editor_scope = parser.global_scope; // necessary for showTabs

         string outputFileName = "../_output/_output.asm";
         pasm_compile (decl_list, outputFileName, sys_dir);   // cmm --pasm (nasm backend uz neni; x.asm + x.o)

         showTabs (parser);
         showResult (outputFileName);
      }
   #endif // USE_CMM
}

/* ---------------------------------------------------------------------- */

void Window::runGccPlugin ()
{
   #ifdef USE_GCC_PLUGIN
   #ifdef USE_CMM
      Edit * edit = getEditor ();
      if (edit != NULL)
      {
         string fileName = getEditorFileName (edit).toStdString ();
         info->append ("run GccPlugin " + str (fileName));

                  /* dcl_file_name _output/name.dcl */
         string dcl_file_name;
         string orig_dir;
         string orig_ext;
         split_dir_name (fileName, orig_dir, dcl_file_name);
         split_name_ext (dcl_file_name, dcl_file_name, orig_ext);
         dcl_file_name = "../_output/" + dcl_file_name + ".dcl";

         string options;
         /*
         if (file_exists (opt_file_name))
         {
            string source;
            split_options (opt_file_name, options, source);
            options = evaluate_options (options);
         }
         */

         project->clear ();
         classes->clear ();
         tree->clear ();
         input->clear ();
         variables->clear ();
         prop->clearTable ();
         info->clear ();

         string cmd = "gcc";

         cmd += " -fplugin=../gccplugin/liblistplugin.so";
         cmd += " -fplugin-arg-liblistplugin-output=" + dcl_file_name;


         cmd += " " + options;
         cmd += " -S";
         cmd += " " + fileName;

         info->clear ();
         info->runCommand (QString::fromStdString (cmd));

         showResult (dcl_file_name);

         #if 1
         try
         #endif
         {
            CmmDeclSect * decl_list = nullptr;

            // CmmParser parser;
            CmmCompiler parser;
            // CmmInitCompiler parser;
            // CmmImportCompiler parser;
            // CmmQtCompiler parser;
            // CmmExtCompiler parser;


            // parser.opt.tolerateIncludes = true;
            parser.open (dcl_file_name);
            parser.nextToken ();

            decl_list = parser.parse_declaration_list ();
            editor_scope = parser.global_scope;

            // variables->showVariables (editor_scope);

            if (decl_list != nullptr) // !?
            {
               left_tools->setCurrentWidget (classes);
               displayClasses (classes, editor_scope);

               left_tools->setCurrentWidget (tree);
               displayCode (tree, &parser);

               left_tools->setCurrentWidget (classes);
            }
            cout << "point 4" << endl;
         }
         #if 1
         catch (IOException & e)
         {
             info->append (str (e.location ()) + ": error: " + str (e.msg));
             selectLine (edit, e.line);
         }
         #endif
      }
   #endif // USE_CMM
   #endif // USE_GCC_PLUGIN
}

/* ---------------------------------------------------------------------- */

void Window::runClangCompletion ()
{
   Edit * edit = getEditor ();
   if (edit != nullptr)
   {
      string fileName  = edit->getFileName ().toStdString();

      QTextCursor cursor = edit->textCursor ();
      unsigned line = cursor.blockNumber () + 1;
      unsigned column = cursor.columnNumber() + 1;

      string_list options = file_options (fileName);

      #ifdef USE_CLANG_AST
         #ifdef USE_CLANG_COMPLETION
            clangCompletion (fileName, line, column, options);
         #endif
      #endif
   }
   cout << "CODE COMPLETE" << endl;
}

void Window::runLibClangCompletion ()
{
   Edit * edit = getEditor ();
   if (edit != nullptr)
   {
      string fileName  = edit->getFileName ().toStdString();

      QTextCursor cursor = edit->textCursor ();
      unsigned line = cursor.blockNumber () + 1;
      unsigned column = cursor.columnNumber() + 1;

      string_list options = file_options (fileName);

      #ifdef USE_LIBCLANG
         #ifdef USE_LIBCLANG_COMPLETION
            libClangCompletion (fileName, line, column, options);
          #endif
      #endif
   }
   cout << "CODE COMPLETE" << endl;
}

/* ---------------------------------------------------------------------- */

void Window::showClangDecl ()
{
   #ifdef USE_CLANG_AST
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         left_tools->setCurrentWidget (tree);
         tree->clear ();
         clangTree (tree, fileName.toStdString ());
         openEditor ("../_output/_all_declarations.cpp"); // !?
         openEditor ("../_output/_used_declarations.cpp"); // !?
      }
   #endif
}

void Window::showLibClangDecl ()
{
   #ifdef USE_LIBCLANG
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         left_tools->setCurrentWidget (tree);
         tree->clear ();
         libClangTree (tree, fileName);
      }
   #endif
}

void Window::showLibToolingDecl ()
{
   #ifdef USE_LIBTOOLING
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         left_tools->setCurrentWidget (tree);
         tree->clear ();
         libToolingTree (tree, fileName);
      }
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::runLibClangUsedDeclarations ()
{
   #ifdef USE_LIBCLANG
      try
      {
         Edit * edit = getEditor ();
         if (edit != NULL)
         {
            string fileName = getEditorFileName (edit).toStdString ();
            string_list options = file_options (fileName);

            clearTabs ();

            CmmImportCompiler parser;
            parser.import_libclang_classes (fileName,  options);
            parser.global_declarations = new CmmItemSect;
            cout << "END OF LIBCLANG IMPORT" << endl;

            showTabs (parser);

            string outputFileName = "../_output/_libclang_used_declarations.cpp";
            // CmmProduct product;
            ToCpp product;
            product.open (outputFileName);
            output_init (&product);

            Sequence < CmmDecl * > & item_list = parser.used_scope->item_list;
            int cnt = item_list.size ();
            for (int inx = 0; inx < cnt; inx ++)
            {
               product.send_declaration (item_list.get (inx));
            }

            output_finish (&product);
            product.close ();
            product.store ();

            showResult (product.getFileName ());
         }
      }
      catch (IOException & e)
      {
         show_error (e.getMessage (), e.getFilename (), e.getLine (), e.getColumn ());
      }
      catch (std::exception & e)
      {
         show_error (e.what ());
      }
      catch (...)
      {
         show_error ("unknown exception");
      }

   #endif // USE_LIBCLANG
}

/* ---------------------------------------------------------------------- */

void Window::runClangJit ()
{
   #ifdef USE_JIT
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         change_file_name (fileName);

         string_list options = file_options (fileName.toStdString ());
         string_list libraries;

         libraries.push_back ("/usr/lib64/libc++.so.1.0"); // Fedora 45
         // libraries.push_back ("/usr/lib/libc++.so.1.0");
         // libraries.push_back ("/usr/lib/libc++abi.so.1.0");

         options.insert (options.begin (), fileName.toStdString ());

         compileAndRun (options,
                        libraries,
                        vector <string> (),
                        vector <string> ());

         cout << "O.K." << endl;
         cout.flush ();
         cerr.flush ();
      }
   #endif
}

void Window::runClangJitNew ()
{
   #ifdef USE_JIT_NEW
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         change_file_name (fileName);

         string_list options = file_options (fileName.toStdString ());
         string_list libraries;

         libraries.push_back ("/usr/lib64/libc++.so.1.0"); // Fedora 45
         // libraries.push_back ("/usr/lib/libc++.so.1.0");
         // libraries.push_back ("/usr/lib/libc++abi.so.1.0");

         options.insert (options.begin (), fileName.toStdString ());

         compileAndRun_new (options,
                            libraries,
                            vector <string> (),
                            vector <string> ());

         cout << "O.K." << endl;
         cout.flush ();
         cerr.flush ();
      }
   #endif
}

void Window::runClangCompiler ()
{
   #ifdef USE_COMPILER
      QString fileName = getCurrentFileName ();
      if (fileName != "")
      {
         string_list options;
         options.push_back (fileName.toStdString ());

         add_list (options, file_options (fileName.toStdString ()));

         compileWithClang (options,
                           "../_output/object.o",
                           "../_output/library.so",
                           "start_func",
                           /* asm */ true );

         cout << "O.K." << endl;
         cout.flush ();
         cerr.flush ();
      }
   #endif
}

void Window::runLldbDebugger ()
{
   #ifdef USE_DEBUGGER
      // QString fileName = getCurrentFileName ();
      QString fileName = "../_output/a.out";
      if (fileName != "")
      {
         debugWithLLDB (this, fileName.toStdString ());
      }
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::runCommandLineAssembler ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      string objFileName = "../_output/a.o";
      string listingFileName = "../_output/a.lst";

      QStringList args;
      args << "-f" << "elf64";
      args << fileName;
      args << "-o" << str (objFileName);
      args << "-l" <<  str (listingFileName);

      cout << "nasm" << args.join (" ") << endl;
      QProcess proc (this);
      int code = proc.execute ("nasm", args); // blocking
      cout << "nasm code " << code << endl;

      if (code == 0)
      {
         showResult (listingFileName);

         args.clear ();
         string outFileName = "../_output/a.out";

         args << str (objFileName);
         args << "-o" <<  str (outFileName);

         cout << "ld" << args.join (" ") << endl;
         code = proc.execute ("ld", args); // blocking
         cout << "ld code " << code << endl;

         if (code == 0)
         {
             args.clear ();
             code = proc.execute (str (outFileName), args); // blocking
             cout << "code " << code << endl;
         }
      }

      /*
      QProcess proc (this);
      proc.execute ("../_output/a.out", QStringList ()); // blocking
      // proc.start ("../_output/a.out", QStringList ()); // non blocking
      */

      cout << "O.K." << endl;
   }
}

void Window::runCommandLineCompiler ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      QString cmd = "gcc";
      // QString cmd = "clang";

      QStringList args;
      args << fileName;

      // args << "-Xclang";
      // args << "-ast-dump";

      // args << "-S";
      // args << "-emit-llvm";
      // args << "-o";
      // args << "-";

      args << "-O0";
      args << "-g";

      args << "-o _output/a.out";

      add_string_list (args, file_options (fileName.toStdString ()));

      int len = args.size ();
      for (int inx = 0; inx < len; inx ++)
           cout << "arg " << args [inx].toStdString () << endl;
       cout << endl;

      for (int inx = 0; inx < len; inx ++)
          cmd = cmd + " " + args [inx];

      info->clear ();
      info->runCommand (cmd);

      QProcess proc (this);
      proc.execute ("../_output/a.out", QStringList ()); // blocking
      // proc.start ("../_output/a.out", QStringList ()); // non blocking

      cout << "O.K." << endl;
   }
}

void Window::compileDynamicLibrary ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      // static int count = 0;
      // count ++;
      // QString outputName = "../_output/library" + QString::number (count) + ".so";
      QString outputName = "../_output/library.so";

      QString cmd = "g++";
      // QString cmd = "clang++";

      QStringList args;
      args << fileName;

      args << "-shared";
      args << "-o";
      args << outputName;

      args << "-O0";
      args << "-g";

      add_string_list (args, file_options (fileName.toStdString ()));

      int len = args.size ();
      for (int inx = 0; inx < len; inx ++)
          cmd = cmd + "   " + args [inx];

      info->runCommand (cmd);
      cout << "compiled" << endl;
      sleep (1);

      QLibrary myLib (outputName);
      if (! myLib.load ())
         cout << myLib.errorString () << endl;
      typedef void (*F) ();
      F func = (F) myLib.resolve ("start_func");
      if (func)
      {
         func ();
         cout << "O.K." << endl;
      }
      else
      {
         cout << "Function not found" << endl;
      }
      // myLib.unload ();
   }
}

void Window::runCommandLineDebugger ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      QString cmd = "gdb";
      // QString cmd = "lldb";

      QStringList args;

      args << "-ex";
      args << "r";

      args << "-args";
      args << "../_output/a.out";

      int len = args.size ();
      for (int inx = 0; inx < len; inx ++)
          cmd = cmd + " " + args [inx];

      info->clear ();
      info->runCommand (cmd);

      // proc.execute ("./a.out", QStringList ());

      cout << "O.K." << endl;
   }
}

/* ---------------------------------------------------------------------- */

void Window::runPython ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      QStringList args;
      args << fileName;
      // cout << "python " << args.join (",").toStdString () << endl;
      QProcess proc (qApp);
      // proc.start ("python", args);
      int code = proc.execute ("python", args);
      // cout << "code " << code << endl;
   }
}

void Window::runJS ()
{
   #ifdef USE_SCRIPT
      JsEngineType engine;

      #ifdef USE_JS_DEBUGGER
          QScriptEngineDebugger debugger;
          debugger.attachTo (&engine);
          QMainWindow * debugWindow = debugger.standardWindow ();
          debugWindow->resize (1024, 640);
      #endif

      JsValueType infoObject = engine.newQObject (info);
      engine.globalObject().setProperty ("info", infoObject);

      engine.evaluate (getCurrentText ());
   #endif
}

void Window::runShell ()
{
   QString fileName = getCurrentFileName ();
   if (fileName != "")
   {
      QStringList args;
      args << fileName;
      QProcess proc (qApp);
      proc.execute ("bash", args);
      // proc.start ("bash", args);
   }
}

/* ---------------------------------------------------------------------- */

void Window::openDemo ()
{
   QAction * act = dynamic_cast <QAction*> (sender ());
   if (act != nullptr)
   {
       QString file_name = "../input/" + act->text ();
       openEditor (file_name);
   }
}

/* ---------------------------------------------------------------------- */

/* Run a program with fork/execve and capture stdout+stderr.  ToaruOS's esh
   has no "&&" and Qt's QProcess/forkfd is unreliable there, so the Examples
   menu does the two steps itself.  The examples are short-lived console
   programs; the GUI thread waits in read() while they run. */
static bool runProgramCapture (const QString &program, const QStringList &args, QString &output)
{
   int fds [2];
   if (pipe (fds) != 0)
   {
      output = "pipe: " + QString (strerror (errno));
      return false;
   }

   pid_t pid = fork ();
   if (pid < 0)
   {
      close (fds [0]);
      close (fds [1]);
      output = "fork: " + QString (strerror (errno));
      return false;
   }

   if (pid == 0)
   {
      close (fds [0]);
      dup2 (fds [1], STDOUT_FILENO);
      dup2 (fds [1], STDERR_FILENO);
      close (fds [1]);

      QList <QByteArray> enc;
      enc << QFile::encodeName (program);
      int len = args.size ();
      for (int inx = 0; inx < len; inx ++)
         enc << QFile::encodeName (args [inx]);

      char ** argv = new char * [len + 2];
      for (int inx = 0; inx <= len; inx ++)
         argv [inx] = enc [inx].data ();
      argv [len + 1] = NULL;

      execv (enc [0].constData (), argv);
      fprintf (stderr, "exec %s: %s\n", enc [0].constData (), strerror (errno));
      _exit (127);
   }

   close (fds [1]);
   QByteArray data;
   char buffer [512];
   ssize_t got;
   while ((got = read (fds [0], buffer, sizeof (buffer))) > 0)
      data.append (buffer, int (got));
   close (fds [0]);

   int status = 0;
   waitpid (pid, &status, 0);
   output = QString::fromLocal8Bit (data);
   return WIFEXITED (status) && WEXITSTATUS (status) == 0;
}

void Window::runExampleFile (QString file_name)
{
   if (file_name == "")
      return;

   openEditor (file_name);

   /* The guest tcc carries its own sysroot (CONFIG_TCCDIR=/extras/tcc); on
      the host the plain "tcc" from PATH is used for testing. */
   QString compiler = "/extras/tcc/bin/tcc";
   if (!QFileInfo (compiler).exists ())
      compiler = "tcc";

   QString program = "/tmp/qedit-" + QFileInfo (file_name).completeBaseName ();

   info->clear ();
   info->append ("$ " + compiler + " -o " + program + " " + file_name);

   QString compiler_output;
   QStringList compiler_args;
   compiler_args << "-o" << program << file_name;

   if (!runProgramCapture (compiler, compiler_args, compiler_output))
   {
      if (compiler_output != "")
         info->append (compiler_output);
      info->append ("compile failed");
      return;
   }

   if (compiler_output != "")
      info->append (compiler_output);

   info->append ("$ " + program);

   QString program_output;
   bool ok = runProgramCapture (program, QStringList (), program_output);
   if (program_output != "")
      info->append (program_output);
   info->append (ok ? "exit 0" : "program failed");
}

void Window::runExample ()
{
   QAction * act = dynamic_cast <QAction *> (sender ());
   if (act != nullptr)
      runExampleFile (act->data ().toString ());
}

void Window::runCurrentFile ()
{
   QString file_name = getCurrentFileName ();
   if (file_name != "")
      runExampleFile (file_name);
}

/* ---------------------------------------------------------------------- */

void Window::openJsonFile ()
{
   #ifdef USE_QDEMO
      QString fileName = QFileDialog::getOpenFileName (this, "Open JSON file");
      if (fileName != "")
      {
         QFile f (fileName);
         if (f.open (QFile::ReadOnly))
         {
             QByteArray code = f.readAll ();
             readJson (code, scene);
             // refreshTree ();
         }
         else
         {
            QMessageBox::warning (this, "Open File Error", "Cannot read file: " + fileName);
         }
      }
   #endif
}

void Window::saveJsonFile ()
{
   #ifdef USE_QDEMO
      QString fileName = QFileDialog::getSaveFileName (this, "Save JSON file");
      if (fileName != "")
      {
         QFile f (fileName);
         if (f.open (QFile::WriteOnly))
         {
             QByteArray code = writeJson (scene);
             f.write (code);
         }
         else
         {
            QMessageBox::warning (this, "Save File Error", "Cannot write file: " + fileName);
         }
      }
   #endif
}

void Window::openXmlFile ()
{
   #ifdef USE_QDEMO
      QString fileName = QFileDialog::getOpenFileName (this, "Open XML file");
      if (fileName != "")
      {
         QFile f (fileName);
         if (f.open (QFile::ReadOnly))
         {
             QXmlStreamReader r (&f);
             readXml (r, scene);
             // refreshTree ();
         }
         else
         {
            QMessageBox::warning (this, "Open File Error", "Cannot read file: " + fileName);
         }
      }
   #endif
}

void Window::saveXmlFile ()
{
   #ifdef USE_QDEMO
      QString fileName = QFileDialog::getSaveFileName (this, "Save XML file");
      if (fileName != "")
      {
         QFile f (fileName);
         if (f.open (QFile::WriteOnly))
         {
             QXmlStreamWriter w (&f);
             writeXml (w, scene);
         }
         else
         {
            QMessageBox::warning (this, "Save File Error", "Cannot write file: " + fileName);
         }
      }
   #endif
}

void Window::showXmlTree ()
{
   #ifdef USE_QDEMO
      QString fileName = QFileDialog::getOpenFileName (this, "Show XML tree");
      if (fileName != "")
      {
         tree->clear ();
         tree->showTab ();
         loadXml (tree, fileName);
      }
   #endif
}

void Window::showSqlTable ()
{
   #ifdef USE_SQL
       tree->clear ();
       tree->showTab ();
       showTabWidget (area);
       DbView * view = new DbView (tabs, scene, tree, info);
       tabs->insertTab (0, view, "SQL");
       showTabWidget (view);
   #endif
}

void Window::showChart ()
{
   #ifdef USE_CHART
       QWidget * view = chartExample (scene);
       tabs->insertTab (0, view, "Chart");
       showTabWidget (view);
   #endif
}

void Window::showSvg ()
{
   #ifdef USE_SVG
       SvgView * view = new SvgView;
       tabs->insertTab (0, view, "SVG");
       showTabWidget (view);
   #endif
}

void Window::showGameBoard ()
{
   #ifdef USE_AREA
       showTabWidget (area);
       #ifdef USE_QDEMO
          drawBoard (scene);
       #endif
   #endif
}

void Window::showTableModel ()
{
   QTableView * view = new QTableView (this);
   tabs->addTab (view, "Table Model");
   showTabWidget (view);

   QStandardItemModel * model = new QStandardItemModel;
   QDir dir ("/big/images");
   dir.setFilter (QDir::Files);
   dir.setNameFilters (QStringList () << "*.jpg");
   QFileInfoList list = dir.entryInfoList ();
   int cnt = list.size ();
   for (int inx = 0; inx < cnt; inx++)
   {
      QFileInfo fi = list [inx];
      QImage image (fi.filePath ());
      QSize size (32, 32);
      QImage small = image.scaled (size, Qt::KeepAspectRatio);
      QPixmap pixmap = QPixmap::fromImage (small);
      QStandardItem * item = new QStandardItem();
      item->setData (QVariant (pixmap), Qt::DecorationRole);
      item->setData (size, Qt::SizeHintRole);
      model->setItem (inx, 0, item);
   }

   view->setModel(model);
}

void Window::showTreeModel ()
{
}

void Window::showOpenInventor ()
{
   #ifdef USE_INVENTOR
       tree->clear ();
       tree->showTab ();
       inventorScene (tree, tabs, prop);
       tabs->setCurrentIndex (tabs->count ());
   #endif
}

/* ---------------------------------------------------------------------- */

void Window::quit ()
{
   close ();
}

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
