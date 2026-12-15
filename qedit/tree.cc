
/* tree.cc */

#include "tree.h"

#if defined(USE_CMM) || defined(USE_GRAM)
   #include "grammar.h"
   #include "gram_data.h"
#endif

#include "code-utils.h"
#include "textio.h"
#include "edit.h"
#include "prop.h"

#include <QHeaderView>
#include <QMenu>

#include <QFileInfo>
#include <QTextBlock>

#include <QApplication>
#include <QMetaMethod>

#include <QStackedWidget>

#include <iostream>
using namespace std;

OPEN_NAMESPACE

inline QString str (string s) { return QString::fromStdString (s); }
inline QString num (int n) { return QString::number (n); }

/* ---------------------------------------------------------------------- */

Tree::Tree (WindowIfc * p_win) :
   QTreeWidget (p_win),
   win (p_win),
   current (nullptr)
{
   header()->hide ();
   connect (this, SIGNAL (itemActivated (QTreeWidgetItem * , int)), this, SLOT (onTreeItemActivated (QTreeWidgetItem * , int)));
   connect (this, SIGNAL (itemClicked (QTreeWidgetItem * , int)), this, SLOT (onItemClicked (QTreeWidgetItem * , int)));

   setContextMenuPolicy (Qt::CustomContextMenu);
   // connect (this, &QTreeWidget::customContextMenuRequested, this, &Tree::onContextMenu);
   connect (this, SIGNAL (customContextMenuRequested (QPoint)), this, SLOT (onContextMenu (QPoint)));
}

void showTabWidget (QWidget * widget)
{
   QWidget * above = widget->parentWidget ();
   while (above != nullptr &&
          dynamic_cast <QTabWidget *> (above) == nullptr &&
          ! widget->property ("tab_widget").toBool())
   {
      widget = above;
      above = above->parentWidget ();
   }

   if (above != nullptr) cout << "FOUND " << above->metaObject()->className() << endl;

   while (above != nullptr &&
          dynamic_cast <QTabWidget *> (above) == nullptr)
   {
      above = above->parentWidget ();
   }

   QTabWidget * tabs = dynamic_cast <QTabWidget *> (above);
   if (tabs != nullptr)
   {
      cout << "TABS " << tabs->metaObject()->className() << endl;
      cout << "WIDGET " << widget->metaObject()->className() << endl;
      cout << "TAB INX " << tabs->indexOf(widget) << endl;
      cout << "SET TAB " << tabs->tabText (tabs->indexOf(widget)) << endl;
      tabs->setCurrentWidget (widget);
      widget->setVisible (true);
      widget->setFocus ();
  }
}

void Tree::showTab ()
{
   showTabWidget (this);
}

void Tree::expandTop ()
{
   int cnt = topLevelItemCount ();
   for (int inx = 0; inx < cnt; inx++)
       expandItem (topLevelItem (inx));
}

void Tree::expandLast ()
{
   int cnt = topLevelItemCount ();
   if (cnt > 0)
       expandItem (topLevelItem (cnt-1));
}


/* CONTEXT MENU */

void Tree::expandFirstItems (QTreeWidgetItem * node)
{
   int cnt = node->childCount ();
   while (cnt > 0)
   {
      node->setExpanded (true);
      cout << "EXPAND " << node->text (0) << endl;
      node = node->child (0); // first
      cnt = node->childCount ();
   }
}

void Tree::expandLastItems (QTreeWidgetItem * node)
{
   int cnt = node->childCount ();
   while (cnt > 0)
   {
      node->setExpanded (true);
      node = node->child (cnt-1); // last
      cnt = node->childCount ();
   }
}

void Tree::expandAllItems (QTreeWidgetItem * node, bool expand)
{
   node->setExpanded (expand);
   int cnt = node->childCount ();
   for (int inx = 0; inx < cnt; inx++)
   {
      expandAllItems (node->child (inx), expand);
   }
}

void Tree::clickItem (QTreeWidgetItem * tree_node)
{
   TreeItem * node = dynamic_cast < TreeItem * > (tree_node);
   if (node != NULL)
   {
      win->showProperties (node);
      win->showEditor (node);
   }
}

void Tree::onItemClicked (QTreeWidgetItem * tree_node, int column)
{
   TreeItem * node = dynamic_cast < TreeItem * > (tree_node);
   if (node != NULL)
   {
      Qt::KeyboardModifiers mask = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
      Qt::KeyboardModifiers mod = QApplication::keyboardModifiers () & mask;
      if (mod == Qt::ShiftModifier)
      {
         cout << "SHIFT CLICK" << endl;
         win->showEditor (node);
      }
      else if (mod == Qt::ControlModifier)
      {
         cout << "CTRL CLICK" << endl;
         win->showProperties (node);
      }
      else if (mod == (Qt::ControlModifier | Qt::ShiftModifier))
      {
         cout << "CTRL SHIFT CLICK" << endl;
      }
      else if (mod == Qt::AltModifier)
      {
         cout << "ALT CLICK" << endl;
         // reserved by Linux Mate
      }
      else if (mod == (Qt::AltModifier | Qt::ControlModifier))
      {
         cout << "CTRL ALT CLICK" << endl;
      }
      else if (mod == (Qt::AltModifier | Qt::ShiftModifier))
      {
         cout << "SHIFT ALT CLICK" << endl;
         // reserved by Linux Mate
      }
      else if (mod == Qt::MetaModifier)
      {
         cout << "WIN CLICK" << endl;
         // expandAllItems (node, false); // hide all items
      }
      else if (mod == (Qt::MetaModifier | Qt::ShiftModifier))
      {
         cout << "WIN SHIFT CLICK" << endl;
         // expandAllItems (node, true);
      }
      else if (mod == (Qt::MetaModifier | Qt::ControlModifier))
      {
         cout << "WIN CTRL CLICK" << endl;
         // expandAllItems (node, false); // hide all items
         // expandFirstItems (node);
      }
      else if (mod == (Qt::MetaModifier | Qt::AltModifier))
      {
         cout << "WIN ALT CLICK" << endl;
         // expandAllItems (node, false); // hide all items
         // expandLastItems (node);
      }
      /*
      else if (mod == (Qt::MetaModifier | Qt::AltModifier | Qt::ControlModifier))
      {
         cout << "CTRL WIN ALT CLICK" << endl;
      }
      */
      else if (mod == 0)
      {
         // cout << "CLICK" << endl;
         clickItem (node);
      }
   }
}

void Tree::onTreeItemActivated (QTreeWidgetItem * tree_node, int column)
{
   // clickItem (tree_node);
}

void Tree::onCurrentItemChanged (QTreeWidgetItem * current, QTreeWidgetItem * previous)
{
   // cout << "currentItemChanged" << current->text (0).toStdString () << endl;
   // clickItem (current);
}

void Tree::displayItem (QTreeWidgetItem * node)
{
   showTab ();

   if (node != nullptr)
   {
      setCurrentItem (node);
      scrollToItem (node);
      node->setExpanded (true);

      clickItem (node);
   }
}

void Tree::onContextMenu (const QPoint & pos)
{
    QTreeWidgetItem * orig_node = itemAt (pos);
    TreeItem * node = dynamic_cast <TreeItem * > (orig_node);
    QMenu menu (this);
    menu.addAction (new QAction ("context menu", &menu));

    if (node != NULL)
    {
       node->contextMenu (&menu);

       #if QT_VERSION >= 0x050000
       int cnt = node->childCount ();
       if (cnt > 0)
       {
            menu.addSeparator ();

            QAction * act = new QAction ("expand items", &menu);
            connect (act, &QAction::triggered, [=] { expandAllItems (node, true); } );
            menu.addAction (act);

            act = new QAction ("expand first items", &menu);
            connect (act, &QAction::triggered, [=] { expandFirstItems (node); } );
            menu.addAction (act);

            act = new QAction ("expand last items", &menu);
            connect (act, &QAction::triggered, [=] { expandLastItems (node); } );
            menu.addAction (act);

            act = new QAction ("collapse items", &menu);
            connect (act, &QAction::triggered, [=] { expandAllItems (node, false); } );
            menu.addAction (act);
       }
       #endif
    }

    if (! menu.isEmpty ())
    {
       QPoint pt (pos);
       menu.exec (mapToGlobal (pos));
    }
}

/* ---------------------------------------------------------------------- */

/* LOOKUP SOURCE */

TreeItem * Tree::lookup (int fileInx, int line, int col, QTreeWidgetItem * branch)
{
    // cout << "LOOKUP" << endl;

    if (branch == nullptr)
       branch = invisibleRootItem ();

    TreeItem * result = nullptr;

    QTreeWidgetItemIterator iter (branch);
    while (*iter)
    {
        TreeItem * node = dynamic_cast <TreeItem *> (*iter);
        if (node != nullptr)
            if (node->src_file == fileInx)
            {
                if (result == nullptr)
                    result = node; // node from required file

                if (line != 0) // target line specified
                   if (node->src_line != 0)
                   {
                       if (result->src_line == 0)
                          result = node; // node with valid line number

                       if (abs (node->src_line - line) < abs (result->src_line - line))
                           result = node; // closer line

                       if (col != 0) // target column specified
                          if (node->src_line == line)
                          {
                              if (result->src_col == 0)
                                 result = node; // node with valid column number

                              if (abs (node->src_col - col) < abs (result->src_col - col))
                                 result = node; // closer column
                          }
                   }
            }
        iter ++;
    }

    displayItem (result);
    return result;
}

/* ---------------------------------------------------------------------- */

/* NOTES */

TreeItem * Tree::openNote (QString txt)
{
    if (current == nullptr)
       current = invisibleRootItem ();
    TreeItem * node = new TreeItem (node, txt);
    current = node;
    return node;
}

void Tree::closeNote ()
{
    if (current != nullptr)
        current = current->parent ();
}

TreeItem * Tree::addNote (QString txt/*, CmmBasic * basic */)
{
   TreeItem * node = openNote (txt /*, basic*/);
   closeNote ();
   return node;
}

/* ---------------------------------------------------------------------- */

TreeItem::TreeItem (QTreeWidget * parent, QString text) :
   QTreeWidgetItem (parent),
   src_file (0),
   src_line (0),
   src_col (0),
   linked_tab_widget (NULL)
{
   if (text != "")
      setText (0, text);
}

TreeItem::TreeItem (QTreeWidgetItem * parent, QString text) :
   QTreeWidgetItem (parent),
   src_file (0),
   src_line (0),
   src_col (0),
   linked_tab_widget (NULL)
{
   if (text != "")
       setText (0, text);
}

/* ---------------------------------------------------------------------- */

#if 0
bool ProxyModel::filterAcceptsRow (int source_row, const QModelIndex & source_parent) const
{
   bool result = true;
   if (! source_parent.isValid ())
   {
       // top level item
       QModelIndex column0 = sourceModel()->index (source_row, 0, source_parent);
       QString text = sourceModel()->data (column0, Qt::DisplayRole).toString ();
       result = text.indexOf (pattern) >= 0;
       cout << "ITEM " << text << " " << result << endl;
   }
   return result;
}
#endif

TreeBox::TreeBox (WindowIfc * p_win, Tree * p_tree) :
   QWidget (p_win),
   tree (p_tree)
{
   filter_line = new QLineEdit (this);

   #if 0
   filter_model = new QSortFilterProxyModel (this);
   filter_model->setSourceModel (tree->model ());
   ((QTreeView *) tree)->setModel (filter_model);
   #endif

   #if 0
   filter_model = new ProxyModel (this);
   filter_model->setSourceModel (tree->model ());
   filter_model->pattern = filter_line->text ();
   filter_model->setFilterFixedString (filter_line->text ());

   dynamic_cast <QTreeView *> (tree)->setModel (filter_model);
   #endif

   QVBoxLayout * layout = new QVBoxLayout ();
   layout->addWidget (filter_line);
   layout->addWidget (tree);
   #if QT_VERSION >= 0x040600
   layout->setContentsMargins (4, 4, 4, 4);
   #endif
   setLayout (layout);

   connect (filter_line, SIGNAL (textChanged (QString)), SLOT (onTextChanged (QString)));
}

void TreeBox::setVisibility (QTreeWidgetItem * branch, bool value)
{
    branch->setHidden (! value);
    int cnt = branch->childCount ();
    for (int inx = 0 ; inx < cnt; inx ++)
        setVisibility (branch->child (inx), value);
}

#if 0
bool TreeBox::filter (QTreeWidgetItem * branch, QString pattern)
{
    bool any = false;

    int cnt = branch->childCount ();
    for (int inx = 0 ; inx < cnt; inx ++)
    {
        bool some = filter (branch->child (inx), pattern);
        if (some) any = true;
    }

    bool one = branch->text(0).indexOf (pattern) >= 0;
    if (one) any = true;

    branch->setExpanded (any);
    branch->setHidden (! any);
    // cout << "ITEM " << branch->text(0) << " " << any << " " << branch->text(0).indexOf (pattern) << endl;
    return any;
}
#endif

bool TreeBox::filter (QTreeWidgetItem * branch, QString pattern)
{
    bool any = false;

    bool one = branch->text(0).indexOf (pattern) >= 0;
    if (one)
    {
        any = true;
        unhide (branch);
    }
    else
    {
       int cnt = branch->childCount ();
       for (int inx = 0 ; inx < cnt; inx ++)
       {
           bool some = filter (branch->child (inx), pattern);
           if (some) any = true;
       }
    }

    branch->setExpanded (any);
    branch->setHidden (! any);
    // cout << "ITEM " << branch->text(0) << " " << any << " " << branch->text(0).indexOf (pattern) << endl;
    return any;
}

void TreeBox::unhide (QTreeWidgetItem * branch)
{
    int cnt = branch->childCount ();
    for (int inx = 0 ; inx < cnt; inx ++)
    {
        unhide (branch->child (inx));
    }
    branch->setHidden (false);
}

void TreeBox::onTextChanged (QString text)
{
   // cout << "TEXT " << text.toStdString () << endl;

   #if 0
   filter_model->setFilterRegExp (QRegExp (text, Qt::CaseInsensitive, QRegExp::FixedString));
   // filter_model->setFilterKeyColumn (0);
   #endif

   #if 0
   filter_model->pattern = text;
   filter_model->setFilterFixedString (text);
   #endif

   #if 0
   QTreeWidgetItemIterator iter (tree);
   while (*iter)
   {
       QTreeWidgetItem * node = *iter;
       node->setHidden (node->text(0).indexOf (text) < 0);
       // cout << "ITEM " << node->text (0) << " " << node->isHidden () << endl;
       iter ++;
   }
   #endif

   if (text == "")
      unhide (tree->invisibleRootItem ());
   else
      filter (tree->invisibleRootItem (), text);

}

/* ---------------------------------------------------------------------- */

Navigator::Navigator (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs) :
    Tree (p_win),
    toolTabs (p_toolTabs),
    editTabs (p_editTabs),
    active (false)
{
    connect (toolTabs, SIGNAL (currentChanged (int)), this, SLOT (onToolChanged ()));
    connect (editTabs, SIGNAL (currentChanged (int)), this, SLOT (onEditorChanged ()));
    header ()->hide ();
}

void Navigator::onToolChanged ()
{
    active = toolTabs->currentWidget () == this;
    if (active)
       showNavigator ();
}

void Navigator::onEditorChanged ()
{
    if (active)
       showNavigator ();
}

void Navigator::showEditorTree (QTreeWidgetItem * branch)
{
    #if QT_VERSION >= 0x040400
    Edit * edit = win->getEditor ();
    if (edit != nullptr)
    {
       int fileInx = recallFileIndex (win->getEditorFileName (edit).toStdString ());

       QHash < QString , TreeItem * > tree_nodes;

       QTextBlock block = edit->document()->firstBlock();
       while (block.isValid ())
       {
          QTextBlock::iterator iter = block.begin ();
          while (! iter.atEnd ())
          {
              QTextFragment fragment = iter.fragment ();
              if (fragment.isValid ())
              {
                 QString name = "";
                 QTextCharFormat fmt = fragment.charFormat ();
                 if (fmt.hasProperty (outlineProperty))
                 {
                    name = fmt.stringProperty (outlineProperty);
                 }
                 else if (fmt.hasProperty (defnProperty))
                 {
                    name = fmt.stringProperty (defnProperty);
                 }
                 else if (fmt.hasProperty (openProperty))
                 {
                    name = fmt.stringProperty (openProperty);
                 }

                 TreeItem * node = nullptr;
                 if (name != "")
                 {
                    if (tree_nodes.contains (name))
                    {
                       node = tree_nodes [name];
                    }
                    else
                    {
                       node = new TreeItem (branch, name);
                       tree_nodes [name] = node;
                    }
                    node->src_file = fileInx;
                    node->src_line = block.blockNumber () + 1;
                 }

                 if (fmt.hasProperty (openProperty))
                 {
                    branch = node;
                 }
                 else if (fmt.hasProperty (closeProperty))
                 {
                    if (branch != nullptr)
                       branch = branch->parent();
                    if (branch == nullptr)
                       branch = invisibleRootItem ();
                 }
              }
              iter ++;
          }
          block = block.next ();
       }
    }
    #endif
}

void Navigator::showNavigator ()
{
    clear ();
    QTreeWidgetItem * branch = invisibleRootItem ();

    QWidget * widget = win->getCurrentTab ();
    NavigatorIfc * ifc = dynamic_cast <NavigatorIfc * > (widget);
    if (ifc != nullptr)
    {
       ifc->displayNavigator (this);
    }
    else
    {
       showEditorTree (branch);
    }
}

/* ---------------------------------------------------------------------- */

Memo::Memo (WindowIfc * p_win) :
    Tree (p_win)
{
    connect (this, SIGNAL (itemActivated (QTreeWidgetItem *, int)), this, SLOT (onTreeItemActivated (QTreeWidgetItem *, int)));
    header ()->hide ();
}

void Memo::onTreeItemActivated (QTreeWidgetItem * tree_node, int column)
{
}

/* ---------------------------------------------------------------------- */

References::References (WindowIfc * p_win) :
    Tree (p_win)
{
    connect (this, SIGNAL (itemActivated (QTreeWidgetItem *, int)), this, SLOT (onTreeItemActivated (QTreeWidgetItem *, int)));
    header ()->hide ();
}

void References::showReferences (QString name, QString qual_name)
{
    #if QT_VERSION >= 0x040400
    showTab ();
    TreeItem * branch = new TreeItem (this, name);

    QTabWidget * tabs = win->getTabs ();
    int cnt = tabs->count ();
    for (int inx = 0; inx < cnt; inx ++)
    {
        QWidget * widget = tabs->widget (inx);
        Edit * edit = dynamic_cast < Edit * > (widget);
        if (edit != nullptr)
        {
            int fileInx = edit->getFileIndex();
            QTextBlock block = edit->document()->firstBlock();
            while (block.isValid ())
            {
               QTextBlock::iterator iter = block.begin ();
               while (! iter.atEnd ())
               {
                  QTextFragment fragment = iter.fragment ();
                  if (fragment.isValid ())
                  {
                     QTextCharFormat fmt = fragment.charFormat ();
                     if (fmt.hasProperty (infoProperty))
                     {
                        QString info = fmt.stringProperty (infoProperty);
                        if (info == qual_name)
                        {
                           int line = block.blockNumber() + 1;
                           QString text = block.text ();
                           text = "line " + QString::number (line) + ": " + text.trimmed ();
                           TreeItem * node = new TreeItem (branch, text);
                           node->src_file = fileInx;
                           node->src_line = line;
                        }
                     }
                  }
                  iter ++;
               }
               block = block.next ();
            }
        }
    }

    branch->setExpanded (true);
    #endif
}

/* ---------------------------------------------------------------------- */

Bookmarks::Bookmarks (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs) :
    Tree (p_win),
    toolTabs (p_toolTabs),
    editTabs (p_editTabs),
    active (false)
{
    connect (toolTabs, SIGNAL (currentChanged (int)), this, SLOT (onToolChanged ()));
    connect (editTabs, SIGNAL (currentChanged (int)), this, SLOT (onEditorChanged ()));
    header ()->hide ();
}

void Bookmarks::onToolChanged ()
{
    active = toolTabs->currentWidget () == this;
    if (active)
       showBookmarks ();
}

void Bookmarks::onEditorChanged ()
{
    if (active)
       showBookmarks ();
}

void Bookmarks::refreshBookmarks ()
{
    if (active)
       showBookmarks ();
}

void Bookmarks::showBookmarks ()
{
    #if QT_VERSION >= 0x040500
    clear ();
    int cnt = editTabs->count ();
    for (int inx = 0; inx < cnt; inx++)
    {
        QWidget * w = editTabs->widget (inx);
        if (Edit * e = dynamic_cast <Edit *> (w))
        {
           bool any = false;
           TreeItem * branch = NULL;
           QString fileName = e->getFileName ();
           BookmarkList bookmarks = e->getBookmarks ();
           // for (Bookmark bookmark : bookmarks)
           int bmk_cnt = bookmarks.count ();
           for (int bmk_inx = 0; bmk_inx < bmk_cnt; bmk_inx ++)
           {
               Bookmark bookmark = bookmarks [bmk_inx];

               if (branch == NULL)
               {
                  QFileInfo fi (fileName);
                  QString text = fi.fileName ();
                  branch = new TreeItem (this, text);
                  branch->src_file = storeFileName (fileName.toStdString ());
                  branch->setToolTip (0, fileName);
                  // branch->setIcon (0, findIcon ("document-open"))
                  branch->setExpanded (true);
               }

               QTextDocument * document = e->document ();
               QString text = document->findBlockByLineNumber (bookmark.line-1).text (); // Qt 4.5
               text = "line " + num (bookmark.line) + ": " + text;
               TreeItem * node = new TreeItem (branch, text);
               node->src_file = branch->src_file;
               node->src_line = bookmark.line;
               node->src_col = bookmark.column;
               // node->setIcon (0, findIcon ("bookmarks"))
               node->setBackground (0, bookmark.getColor ());
           }

        }
    }
    #endif
}

/* ---------------------------------------------------------------------- */

Documents::Documents (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs) :
    Tree (p_win),
    toolTabs (p_toolTabs),
    editTabs (p_editTabs),
    active (false)
{
    connect (toolTabs, SIGNAL (currentChanged (int)), this, SLOT (onToolChanged ()));
    connect (editTabs, SIGNAL (currentChanged (int)), this, SLOT (onEditorChanged ()));
    header ()->hide ();
}

void Documents::onToolChanged ()
{
    active = toolTabs->currentWidget () == this;
    if (active)
       showData ();
}

void Documents::onEditorChanged ()
{
    if (active)
       showData ();
}

void Documents::showData ()
{
    clear ();
    int cnt = editTabs->count ();
    for (int inx = 0; inx < cnt; inx++)
    {
        QWidget * w = editTabs->widget (inx);
        if (Edit * e = dynamic_cast <Edit *> (w))
        {
           QString fileName = e->getFileName ();
           QFileInfo fi (fileName);
           QString text = fi.fileName ();
           TreeItem * node = new TreeItem (this, text);
           node->setToolTip (0, fileName);
           node->src_file = storeFileName (fileName.toStdString ());
           node->setIcon (0, findIcon ("document-open"));
           node->linked_tab_widget = w; // switch tab
           #ifdef ALL
           node->obj_qt = w; // show properties
           #endif
        }
        else
        {
           QString text = editTabs->tabText (inx);
           TreeItem * node = new TreeItem (this, text);
           node->setIcon (0, findIcon ("document-closed"));
           node->linked_tab_widget = w;
           // node->obj_qt = w;
        }
    }
}

/* ---------------------------------------------------------------------- */

Structure::Structure (WindowIfc * p_win, QTabWidget * p_toolTabs, QTabWidget * p_editTabs) :
    Tree (p_win),
    toolTabs (p_toolTabs),
    editTabs (p_editTabs),
    active (false)
{
    connect (toolTabs, SIGNAL (currentChanged (int)), this, SLOT (onToolChanged ()));
    connect (editTabs, SIGNAL (currentChanged (int)), this, SLOT (onEditorChanged ()));
    header ()->hide ();
}

void Structure::onToolChanged ()
{
    active = toolTabs->currentWidget () == this;
    if (active)
       showStructure ();
}

void Structure::onEditorChanged ()
{
    if (active)
       showStructure ();
}

void Structure::showStructure ()
{
    #if QT_VERSION >= 0x040400
    clear ();
    Edit * edit = win->getEditor ();
    if (edit != nullptr)
    {
       int fileInx = recallFileIndex (win->getEditorFileName (edit).toStdString ());

       TreeItem * branch = new TreeItem (this, "extra selections");
       QList <QTextEdit::ExtraSelection> extraSelections = edit->extraSelections ();

       int cnt = extraSelections.count ();
       for (int inx = 0; inx < cnt; inx++)
       {
           QTextEdit::ExtraSelection selection = extraSelections[inx];
           QTextCursor cursor = selection.cursor;
           QTextCharFormat fmt = selection.format;
           int line = cursor.blockNumber ();
           // TreeItem * node = new TreeItem (branch, "block " + num (line));
           TreeItem * node = new TreeItem (branch, "line " + num (line+1));
           node->src_file = fileInx;
           node->src_line = line + 1;
           displayFormat (node, fmt);
       }

       QTextBlock block = edit->document()->firstBlock();
       while (block.isValid ())
       {
          int line = block.blockNumber ();
          // branch = new TreeItem (this, "block " + num (line) + " " + block.text ());
          branch = new TreeItem (this, "line " + num (line+1) + " " + block.text ());
          branch->src_file = fileInx;
          branch->src_line = line + 1;

          QTextBlockFormat fmt = block.blockFormat ();
          displayFormat (branch, fmt);

          QTextBlock::iterator iter = block.begin ();
          while (! iter.atEnd ())
          {
             QTextFragment fragment = iter.fragment ();
             if (fragment.isValid ())
             {
                QTextCharFormat fmt = fragment.charFormat ();
                if (anyProperty (fmt))
                {
                   TreeItem * node = new TreeItem (branch, "fragment " + fragment.text ());
                   displayFormat (node, fmt);
                }
             }
             iter ++;
          }
          block = block.next ();
       }
    }
    #endif
}

bool Structure::anyProperty (QTextCharFormat & fmt)
{
   return
          #if QT_VERSION >= 0x040400
          fmt.hasProperty (QTextFormat::TextToolTip) ||
          #endif
          fmt.hasProperty (bookmarkProperty)  ||
          fmt.hasProperty (locationProperty) ||
          fmt.hasProperty (infoProperty) ||
          fmt.hasProperty (defnProperty) ||
          fmt.hasProperty (ownerProperty) ||
          fmt.hasProperty (openProperty) ||
          fmt.hasProperty (closeProperty) ||
          fmt.hasProperty (outlineProperty) ;
}

void Structure::displayProperty (QTreeWidgetItem * branch, QTextFormat & fmt, QString title, int property)
{
   if (fmt.hasProperty (property))
       new TreeItem (branch, title + ": " + fmt.stringProperty (property));
}

void Structure::displayFormat (QTreeWidgetItem * branch, QTextFormat & fmt)
{
   branch->setForeground (0, fmt.foreground ());
   branch->setBackground (0, fmt.background ());

   if (fmt.hasProperty (bookmarkProperty))
   {
      int inx = fmt.intProperty (bookmarkProperty);
      TreeItem * node = new TreeItem (branch, "bookmark: " +  num (fmt.intProperty (bookmarkProperty)));
      if (inx >= 1 and inx <= bookmark_color_count)
         node->setBackground (0, bookmark_colors [inx-1]);
   }

   #if QT_VERSION >= 0x040400
   displayProperty (branch, fmt, "tooltip", QTextFormat::TextToolTip);
   #endif
   displayProperty (branch, fmt, "location", locationProperty);
   displayProperty (branch, fmt, "info", infoProperty);
   displayProperty (branch, fmt, "defn", defnProperty);
   displayProperty (branch, fmt, "open", openProperty);
   displayProperty (branch, fmt, "close", closeProperty);
   displayProperty (branch, fmt, "outline", outlineProperty);
}

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
