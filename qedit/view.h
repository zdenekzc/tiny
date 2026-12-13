#ifndef VIEW_H
#define VIEW_H

#include <QMainWindow>

#include <QTabWidget>
#include <QSplitter>
#include <QVBoxLayout>

#include "ifc.h"
#include "opt.h"
#include "edit.h"
#include "tree.h"
#include "prop.h"
#include "info.h"

#include "collection.h"

#ifdef USE_CMM
   #include "code-tree.h"
#endif

#ifdef USE_AREA
   #include "area.h"
#endif

#ifdef USE_FILES
   #include "files.h"
#endif

#ifdef USE_GREP
   #include "grep.h"
#endif

OPEN_NAMESPACE

class Window;

/* ---------------------------------------------------------------------- */

class ShowTab : public QObject
{
Q_OBJECT
private:
    Window * win;
    QWidget * one_tab;
public:
    ShowTab (Window * p_win, QWidget * p_tab);
    ~ ShowTab ();
public slots:
    void select ();
    void jump ();
};

/* ---------------------------------------------------------------------- */

class Window : public WindowIfc
{
    Q_OBJECT

public:
    Window (WindowIfc * parent = NULL);
    ~ Window ();

private :
    QMenu * fileMenu;
    QMenu * editMenu;
    QMenu * viewMenu;
    QMenu * runMenu;
    QMenu * demoMenu;
    QMenu * examplesMenu;
    QMenu * tabsMenu;
    QMenu * jumpMenu;

private:
    Tree * project;
    Tree * classes;
    Tree * tree;
    Tree * input;
    Tree * variables;

    TreeBox * class_box;
    TreeBox * variable_box;

    Bookmarks * bookmarks;
    Documents * documents;

    #ifdef USE_AREA
       AreaWidget * area;
       QGraphicsScene * scene;
    #endif

    #ifdef USE_FILES
        FileView * file_view;
    #endif

    #ifdef USE_GREP
       GrepView * grep_view;
    #endif

    Navigator * navigator;
    Structure * structure;

    Memo * memo;
    References * references;

    PropertyTable * prop;

    QTabWidget * left_tools;
    QTabWidget * right_tools;

    QWidget * middle_widget;
    QVBoxLayout * middle_layout;

    QSplitter * tabs_splitter;

    QTabWidget * tabs;
    QTabWidget * second_tabs;

    QTextEdit * empty_edit;
    FindBox * find_box;
    GoToLineBox * line_box;

    QSplitter * vsplitter;
    QSplitter * hsplitter;

    Info * info;

    QHash < QString, Edit * > sourceEditors;

    CmmScope * editor_scope;

    QTreeWidgetItem * output_branch;

private:
    void readFile (Edit * edit, QString fileName);

    void addMenuItem (QMenu * menu, QString title, QObject * obj, const char * slot, const char * shortcut = NULL, const char * note = NULL);

    void addView (QString title, QWidget * widget);
    void addTab (QWidget * widget, QString title) override { tabs->addTab (widget, title); tabs->setCurrentWidget (widget); }

    void addTool (QTabWidget * tool_tab, QWidget * widget, QString title, QString shortcut = "", QString icon_name = "", bool add_jump = true);
    void addLeftTool (QWidget * widget, QString title) override { addTool (left_tools, widget, title); left_tools->setCurrentWidget (widget); }
    void addRightTool (QWidget * widget, QString title) override { addTool (right_tools, widget, title); right_tools->setCurrentWidget (widget); }

    void moveToWin (QTabWidget * source, QTabWidget * target);

public:
    Edit * getEditor () override;
    QString getEditorFileName (Edit * edit) override;
    QString getCurrentFileName ();
    QString getCurrentText ();

    QWidget * getCurrentTab () override;
    QTabWidget * getTabs () override { return tabs; }

    QTabWidget * getTabWidget ();

    #ifdef USE_KTEXT
       QTextEdit * openEditor (QString fileName, int line = 0, int col = 0) override;
    #else
       Edit * openEditor (QString fileName, int line = 0, int col = 0) override;
    #endif

    void showResult (string fileName);

    void showEditor (TreeItem * node);

    void removeEmptyEditor ();

    void addDemo (QString file_name, const char * note = NULL);
    void addDemoSeparator ();

    void addExample (QString file_name);
    void runExampleFile (QString file_name);

    Tree * getTree () override { return tree; }
    Tree * getClasses () override  { return classes; }
    Tree * getVariables () override  { return variables; }

    Memo * getMemo () override { return memo; }
    References * getReferences () override { return references; }

    PropertyTable * getProp () override { return prop; }

    Info * getInfo () override { return info; }

    void treeLookup (int fileInx, int line, int column) override;
    void jumpToObject (QString name) override;
    void showObjectProperties (QString name) override;

    void showMemo (QString name) override;
    void showReferences (QString name) override;

    void showProperties (TreeItem * item) override ;

    TreeItem * openNote (QString txt) override { return variables->openNote (txt); }
    TreeItem * addNote (QString txt) override { return variables->addNote (txt); }
    void closeNote () override { return variables->closeNote (); }

    // void addInfoText (const char * txt, int len) override;
    void showStatus (QString text) override;

    void refreshBookmarks () override;

    void openIDE (QString fileName, int line = 0, int col = 0) override;

    void loadUI (QString fileName);

    void processGrammar (string file_name);

    CmmScope * getEditorScope () override { return editor_scope; }

public slots:
    void openFile ();
    void saveFile ();
    void saveFileAs ();
    void reloadFile ();
    void quit ();

    void indent ();
    void unindent ();

    void comment ();
    void uncomment ();

    void setBookmark ();
    void prevBookmark ();
    void nextBookmark ();
    void clearBookmarks ();

    void find ();
    void findPrev ();
    void findNext ();
    void replace ();
    void findSelected ();
    void findIncremental ();
    void goToLine ();
    void findInFiles ();

    void enlargeFont ();
    void shrinkFont ();

    void prevFunction ();
    void nextFunction ();

    void moveLinesUp ();
    void moveLinesDown ();

    void prevTab ();
    void nextTab ();
    void firstTab ();
    void lastTab ();

    void leftWin ();
    void rightWin ();

    void moveToLeftWin ();
    void moveToRightWin ();

    void showRightWin ();
    void hideRightWin ();

    void showQtClasses ();
    void showLibraries ();

    void showUI ();
    void showLocalDesigner ();
    void showDesigner ();
    void showCmmQt ();
    void showQtObject ();

    void clearTabs ();
    #ifdef USE_CMM
       void showTabs (CmmCompiler & parser);
    #endif

    void runImport ();
    void runBasic ();
    void runCode ();
    void runCmm ();
    void runCmmToPy ();
    void runCmmToC ();
    void runLlvmIR ();
    void runAsmJit ();
    void runNasm ();

    void runGrammar ();
    void runGccPlugin ();

    void runLibClangUsedDeclarations ();

    void runClangCompletion ();
    void runLibClangCompletion ();

    void showClangDecl ();
    void showLibClangDecl ();
    void showLibToolingDecl ();

    void runClangJit ();
    void runClangJitNew ();

    void runClangCompiler ();
    void runLldbDebugger ();

    void compileDynamicLibrary ();
    void runCommandLineAssembler ();
    void runCommandLineCompiler ();
    void runCommandLineDebugger ();

    void runPython ();
    void runJS ();
    void runShell ();

    void openDemo ();
    void runExample ();
    void runCurrentFile ();

    void openJsonFile ();
    void saveJsonFile ();
    void openXmlFile ();
    void saveXmlFile ();

    void showXmlTree ();
    void showSqlTable ();
    void showChart ();
    void showSvg ();
    void showGameBoard ();
    void showTableModel ();
    void showTreeModel ();
    void showOpenInventor ();
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all

#endif // VIEW_H
