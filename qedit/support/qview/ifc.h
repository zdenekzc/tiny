#ifndef IFC_H
#define IFC_H

#include "std.h"

#include <QString>
#include <QTextEdit>
#include <QTabWidget>
#include <QMainWindow>

#include <iostream>

inline std::ostream & operator << (std::ostream & str, const QString & string)
{
    return str << string.toStdString ();
}

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

class Edit;

class Tree;
class TreeItem;

class Memo;
class References;

class PropertyTable;
class Info;

class CmmBasic;
class CmmScope;

/* ---------------------------------------------------------------------- */

class WindowIfc : public QMainWindow
{
public:
    WindowIfc (QWidget * parent = NULL) : QMainWindow (parent) { }

    virtual Edit * getEditor () = 0;
    virtual QString getEditorFileName (Edit * edit) = 0;

    #ifdef USE_KTEXT
       virtual QTextEdit * openEditor (QString fileName, int line = 0, int col = 0) = 0;
    #else
       virtual Edit * openEditor (QString fileName, int line = 0, int col = 0) = 0;
    #endif

    virtual void showEditor (TreeItem * item) = 0;

    virtual Tree * getTree () = 0;
    virtual Tree * getClasses () = 0;
    virtual Tree * getVariables () = 0;

    virtual Memo * getMemo () = 0;
    virtual References * getReferences () = 0;

    virtual PropertyTable * getProp () = 0;

    virtual Info * getInfo () = 0;

    virtual void treeLookup (int fileInx, int line, int column) = 0;
    virtual void jumpToObject (QString name) = 0;
    virtual void showObjectProperties (QString name) = 0;

    virtual void showMemo (QString name) = 0;
    virtual void showReferences (QString name) = 0;

    virtual void showProperties (TreeItem * item) = 0;

    virtual TreeItem * openNote (QString txt) = 0;
    virtual TreeItem * addNote (QString txt) = 0;
    virtual void closeNote () = 0;

    virtual void addLeftTool (QWidget * widget, QString title) = 0;
    virtual void addRightTool (QWidget * widget, QString title) = 0;
    virtual void addTab (QWidget * widget, QString title) = 0;
    virtual QWidget * getCurrentTab () = 0;
    virtual QTabWidget * getTabs () = 0;

    virtual void showStatus (QString text) = 0;

    virtual void refreshBookmarks () = 0;

    virtual void openIDE (QString fileName, int line = 0, int col = 0) = 0;

    virtual CmmScope * getEditorScope () = 0;
};

/* ---------------------------------------------------------------------- */

class NavigatorIfc
{
public:
    virtual void displayNavigator (Tree * tree) = 0;
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

USING_NAMESPACE // important for ..._moc.cpp files

/* ---------------------------------------------------------------------- */

#endif // IFC_H
