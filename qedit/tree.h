#ifndef TREE_H
#define TREE_H

#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QGraphicsItem>
#include <QTextEdit> // QTextCharFormat

#include "ifc.h"

/* ---------------------------------------------------------------------- */

OPEN_NAMESPACE

class PropertyTable;

/* ---------------------------------------------------------------------- */

class TreeItem : public QTreeWidgetItem
{
public:
    int src_file;
    int src_line;
    int src_col;

    QWidget * linked_tab_widget;

public:
    TreeItem (QTreeWidget * parent, QString text = "");
    TreeItem (QTreeWidgetItem * parent = NULL, QString text = "");

    virtual void contextMenu (QMenu * menu) { }
    virtual void showProperties (PropertyTable * prop) { }
    virtual void storeProperty (QString name, QVariant value) { }

};

/* ---------------------------------------------------------------------- */

class Tree : public QTreeWidget
{
    Q_OBJECT

public:
    explicit Tree (WindowIfc * p_win = NULL);

    void showTab ();
    void expandTop ();
    void expandLast ();

    // void showProperties (TreeItem * node);
    // void showEditor (TreeItem * node);

    void clickItem (QTreeWidgetItem * node);
    void displayItem (QTreeWidgetItem * node);

    void expandFirstItems (QTreeWidgetItem * node);
    void expandLastItems (QTreeWidgetItem * node);
    void expandAllItems (QTreeWidgetItem * node, bool expand = true);

    TreeItem * lookup (int fileInx, int line, int col, QTreeWidgetItem * branch = nullptr);

protected:
    WindowIfc * win;

public slots:
    void onItemClicked (QTreeWidgetItem * node, int column);
    void onTreeItemActivated (QTreeWidgetItem * node, int column);
    void onCurrentItemChanged (QTreeWidgetItem * current, QTreeWidgetItem * previous);
    void onContextMenu (const QPoint & pos);

private:
   /* Notes */
   QTreeWidgetItem * current;
public:
   TreeItem * openNote (QString txt /* , CmmBasic * basic = nullptr */);
   TreeItem * addNote (QString txt /* , CmmBasic * basic = nullptr */);
   void closeNote ();
};

/* ---------------------------------------------------------------------- */

#if 0
class ProxyModel : public QSortFilterProxyModel
{
public:
   QString pattern;
   ProxyModel (QWidget * parent) : QSortFilterProxyModel (parent) { }
   bool filterAcceptsRow (int source_row, const QModelIndex & source_parent) const override;
};
#endif

class TreeBox : public QWidget
{
   Q_OBJECT

public:
   Tree * tree;
   QLineEdit * filter_line;

   #if 0
   QSortFilterProxyModel * filter_model;
   #endif

   #if 0
   WidgetProxyModel * filter_model;
   #endif

   TreeBox (WindowIfc * p_win, Tree * p_tree);
   void setVisibility (QTreeWidgetItem * branch, bool value);
   bool filter (QTreeWidgetItem * branch, QString pattern);
   void unhide (QTreeWidgetItem * branch);

public slots:
   void onTextChanged (QString text);
};

/* ---------------------------------------------------------------------- */

class Navigator : public Tree
{
   Q_OBJECT

private:
    QTabWidget * toolTabs;
    QTabWidget * editTabs;
    bool active;

public:
    Navigator (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs);
    void showEditorTree (QTreeWidgetItem * branch);
    void showNavigator ();

public slots:
    void onToolChanged ();
    void onEditorChanged ();
};

/* ---------------------------------------------------------------------- */

class Memo : public Tree
{
   Q_OBJECT

public:
    Memo (WindowIfc * p_win);

public slots:
    void onTreeItemActivated (QTreeWidgetItem * tree_node, int column);

private:
    // CodeTreeItem * showItem (QTreeWidgetItem * branch, CmmDecl * decl);
public:
    // void showMemo (QString qual_name);
};

/* ---------------------------------------------------------------------- */

class References : public Tree
{
public:
    References (WindowIfc * p_win);
    void showReferences (QString name, QString qual_name);
};

/* ---------------------------------------------------------------------- */

class Bookmarks : public Tree
{
   Q_OBJECT

private:
    QTabWidget * toolTabs;
    QTabWidget * editTabs;
    bool active;

public:
    Bookmarks (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs);
    void refreshBookmarks ();
    void showBookmarks ();

public slots:
    void onToolChanged ();
    void onEditorChanged ();
};

/* ---------------------------------------------------------------------- */

class Documents : public Tree
{
   Q_OBJECT

private:
    QTabWidget * toolTabs;
    QTabWidget * editTabs;
    bool active;

public:
    Documents (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs);
    void showData ();

public slots:
    void onToolChanged ();
    void onEditorChanged ();
};

/* ---------------------------------------------------------------------- */

class Structure : public Tree
{
   Q_OBJECT

private:
    QTabWidget * toolTabs;
    QTabWidget * editTabs;
    bool active;

    bool anyProperty (QTextCharFormat & fmt);
    void displayProperty (QTreeWidgetItem * branch, QTextFormat & fmt, QString title, int property);
    void displayFormat (QTreeWidgetItem * branch, QTextFormat & fmt);

public:
    Structure (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs);
    void showStructure ();

public slots:
    void onToolChanged ();
    void onEditorChanged ();
};

/* ---------------------------------------------------------------------- */

void showTabWidget (QWidget * widget);

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all

#endif // TREE_H
