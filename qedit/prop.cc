
/* prop.cc */

#include "prop.h"

#include "ifc.h"
#include "tree.h"
#include "code-utils.h"
#ifdef USE_CMM
   #include "code-tree.h"
#endif

#include <QPen>
#include <QColorDialog>
#include <QVariant>

#include <QHeaderView>
#include <QVBoxLayout>

#include <QMetaProperty>

OPEN_NAMESPACE

inline QString str (string s) { return QString::fromStdString (s); }
// inline QString num (int n) { return QString::number (n); }

/* ---------------------------------------------------------------------- */

PropertyTable::PropertyTable (WindowIfc * p_win) :
    QTableWidget (p_win),
    win (p_win),
    tree (NULL),
    tree_item (NULL),
    editable (false)
{
    setColumnCount (2);

    QStringList labels;
    labels << "Name" << "Value";
    setHorizontalHeaderLabels (labels);

    horizontalHeader()->setStretchLastSection (true);

    setItemDelegate (new CustomDelegate (win, tree, this));
    setEditTriggers (QAbstractItemView::AllEditTriggers);

    // connect (this, &QTableWidget::itemChanged, this, &PropertyTable::onItemChanged);
    connect (this, SIGNAL (itemChanged (QTableWidgetItem*)), this, SLOT (onItemChanged (QTableWidgetItem*)));
}

void PropertyTable::clearTable ()
{
   editable = false;
   setRowCount (0);
}

/* ---------------------------------------------------------------------- */

PropertyItem * PropertyTable::addTableLine (QString name, QString value)
{
    int cnt = rowCount ();
    setRowCount (cnt+1);

    QTableWidgetItem * name_node = new QTableWidgetItem;
    name_node->setText (name);
    setItem (cnt, 0, name_node);

    PropertyItem * node = new PropertyItem;
    node->setText (value);
    setItem (cnt, 1, node);

    return node;
}

PropertyItem * PropertyTable::addVariant (QString name, QVariant value, QString tooltip)
{
    PropertyItem * node = addTableLine (name, "");
    node->setData (Qt::EditRole, value);
    if (tooltip != "")
    {
       node->setToolTip (tooltip);
    }
    return node;
}

void PropertyTable::addBool (QString name, bool value)
{
    PropertyItem * node = addTableLine (name, "" /* value ? "true" : "false" */);
    node->setData (Qt::EditRole, value);
    // node->setFlags (node->flags () | Qt::ItemIsUserCheckable);
    // node->setData (Qt::CheckStateRole, value ? Qt::Checked : Qt::Unchecked);
    // node->setData (Qt::UserRole, "boolean");
}

void PropertyTable::addInt (QString name, int value)
{
    PropertyItem * node = addTableLine (name, "" /* QString::number (value) */);
    node->setData (Qt::EditRole, value);
}

void PropertyTable::addPointer (QString name, void * value)
{
    PropertyItem * node = addTableLine (name, "0x" + QString::number ((long long) value, 16));
    // node->setData (Qt::EditRole, value);
}

void PropertyTable::addDouble (QString name, double value)
{
    PropertyItem * node = addTableLine (name, "" /* QString::number (value) */);
    node->setData (Qt::EditRole, value);
}

void PropertyTable::addString (QString name, QString value)
{
    PropertyItem * node = addTableLine (name, "" /* value */);
    node->setData (Qt::EditRole, value);
}

void PropertyTable::addColor (QString name, QColor value)
{
    PropertyItem * node = addTableLine (name, "" /* value.name() */);
    node->setData (Qt::EditRole, value);
    // node->setData (Qt::DecorationRole, value);
}

void PropertyTable::addFont (QString name, QFont value)
{
    PropertyItem * node = addTableLine (name, "" /* value.name() */);
    node->setData (Qt::EditRole, value);
    // node->setData (Qt::DecorationRole, value);
}

void PropertyTable::addList (QString name, QStringList value)
{
    PropertyItem * node = addTableLine (name, "");
    node->setData (Qt::EditRole, value);
}

void PropertyTable::addBasic (QString name, QString text, CmmBasic * value)
{
    PropertyItem * node = addTableLine (name, text);
    node->basic = value;
}

/* ---------------------------------------------------------------------- */

void PropertyTable::onItemChanged (QTableWidgetItem * node)
{
    int line = node->row ();
    int col = node->column ();
    if (col == 1 && editable)
    {
        QString name = item (line, 0)->text ();
        QVariant value = node->text ();

        if (tree_item != NULL)
        {
           tree_item->storeProperty (name, value);
        }
    }
}

void PropertyTable::showProperties (TreeItem * node)
{
    clearTable ();
    tree = dynamic_cast <Tree *> (node->treeWidget ());
    tree_item = node;
    if (node != NULL)
    {
       addString ("(file name)", str ((recallFileName (node->src_file))));
       addInt ("src_file", node->src_file);
       addInt ("src_line", node->src_line);
       addInt ("src_col", node->src_col);

       if (node->linked_tab_widget != NULL)
       {
           addPointer ("linked_tab_widget", node->linked_tab_widget);
           // cout << "LINKED WIDGET" << endl;
           showTabWidget (node->linked_tab_widget);

           #ifdef ALL
           win->getClasses()->displayQtWidgets (node->linked_tab_widget);
           #endif
       }

       node->showProperties (this);
    }
    editable = true;
}

/* ---------------------------------------------------------------------- */

QWidget * CustomDelegate::createEditor (QWidget * parent,
                                        const QStyleOptionViewItem & option,
                                        const QModelIndex & index) const
{
   CustomEditor * editor = new CustomEditor (parent);
   editor->win = win;
   editor->table = table;

   int line = index.row ();
   PropertyItem * item = dynamic_cast <PropertyItem *> (table->item (line, 1));
   if (item != NULL)
   {
       editor->basic = item->basic;
   }

   if (editor->basic != NULL)
   {
      editor->enable_dialog = true;
      editor->enable_basic_dialog = true;
   }

   if (index.column () == 1)
   {
      QVariant value = index.data (Qt::EditRole);
      QVariant::Type type = value.type ();

      if (type == QVariant::Bool || index.data(Qt::UserRole).toString () == "boolean")
      {
          editor->enable_checkbox = true;
      }
      else if (type == QVariant::Int)
      {
          editor->enable_numeric = true;
      }
      else if (type == QVariant::Double)
      {
          editor->enable_real = true;
      }
      else if (type == QVariant::String)
      {
          editor->enable_text = true;
      }
      else if (type == QVariant::Bool)
      {
          editor->enable_checkbox = true;
      }
      else if (type == QVariant::StringList)
      {
          editor->enable_list = true;
          editor->list_values = value.toStringList ();
      }
      else if (type == QVariant::Color)
      {
         editor->enable_dialog = true;
         editor->enable_color_dialog = true;
      }

      QHBoxLayout * layout = new QHBoxLayout (editor);
      #if QT_VERSION < 0x050000
         layout->setMargin (0);
      #else
         layout->setContentsMargins (0, 0, 0, 0);
      #endif
      layout->setSpacing (0);
      editor->setLayout (layout);

      if (editor->enable_list)
      {
         editor->combo_box = new QComboBox (editor);
         layout->addWidget (editor->combo_box);

         int cnt = editor->list_values.count ();
         for (int inx = 0; inx < cnt; inx++)
            editor->combo_box->addItem (editor->list_values [inx]);
         if (cnt > 0)
            editor->combo_box->setCurrentIndex (0);
      }

      if (editor->enable_checkbox)
      {
         editor->check_box = new QCheckBox (editor);
         layout->addWidget (editor->check_box);
      }

      if (editor->enable_text)
      {
         editor->line_edit = new QLineEdit (editor);
         layout->addWidget (editor->line_edit);
      }

      if (editor->enable_numeric)
      {
          editor->numeric_edit = new QSpinBox (editor);
          editor->numeric_edit->setMaximum (1000);
          layout->addWidget (editor->numeric_edit);
      }

      if (editor->enable_real)
      {
         editor->real_edit = new QDoubleSpinBox (editor);
         layout->addWidget (editor->real_edit);
      }

      if (editor->enable_dialog)
      {
         editor->button = new QPushButton (editor);
         editor->button->setText ("...");
         editor->button->setMaximumWidth (32);
         layout->addWidget (editor->button);

         connect (editor->button, SIGNAL (clicked ()), editor, SLOT (onDialogClick ()));
      }
   }

   return editor;
}

void CustomDelegate::setEditorData (QWidget * param_editor,
                                    const QModelIndex & index) const
{
   CustomEditor * editor = dynamic_cast < CustomEditor * > (param_editor);
   editor->node = dynamic_cast < PropertyItem * > (table->item (index.row(), index.column ()));

   QVariant value = index.data (Qt::EditRole);

   if (editor->check_box != NULL)
   {
      editor->check_box->setChecked (value.toBool ());
   }

   if (editor->line_edit != NULL)
   {
      editor->line_edit->setText (value.toString ());
   }

   if (editor->numeric_edit != NULL)
   {
      editor->numeric_edit->setValue (value.toInt ());
   }

   if (editor->real_edit != NULL)
   {
      editor->real_edit->setValue (value.toDouble ());
   }
}

void CustomDelegate::setModelData (QWidget * param_editor,
                                   QAbstractItemModel * model,
                                   const QModelIndex & index) const
{
   CustomEditor * editor = dynamic_cast < CustomEditor * > (param_editor);
   // assert (editor != NULL);

   if (editor->check_box != NULL)
   {
      bool val = editor->check_box->isChecked ();
      model->setData (index, val);
   }

   if (editor->line_edit != NULL)
   {
      QString txt = editor->line_edit->text ();
      model->setData (index, txt);
   }

   if (editor->numeric_edit != NULL)
   {
      int val = editor->numeric_edit->value ();
      model->setData (index, val);
   }

   if (editor->real_edit != NULL)
   {
      double val = editor->real_edit->value ();
      model->setData (index, val);
   }
}

/*
void CustomDelegate::updateEditorGeometry (QWidget * param_editor,
                                           const QStyleOptionViewItem & option,
                                           const QModelIndex &index) const
{
    QStyledItemDelegate::updateEditorGeometry (param_editor, option, index);
    // param_editor->setGeometry (param_editor->geometry().adjusted(0, 0, -1, -1));
}

QSize CustomDelegate::sizeHint (const QStyleOptionViewItem & option,
                               const QModelIndex & index) const
{
    return QStyledItemDelegate::sizeHint (option, index) + QSize (16, 16);
}
*/

void CustomEditor::onDialogClick ()
{
    if (enable_color_dialog)
    {
       QVariant value = node->data (Qt::EditRole);
       QColor color = value.value <QColor> ();
       color = QColorDialog::getColor (color);
       if (color.isValid ())
       {
           node->setData (Qt::DisplayRole, color);
           node->setData (Qt::EditRole, color);
       }
    }

#ifdef USE_CMM
    if (enable_basic_dialog)
    {
       Tree * tree = table->getTree ();
       if (tree != nullptr)
       {
          TreeItem * item = findBasic (tree, basic);
          if (item != nullptr)
          {
             tree->displayItem (item);
          }
       }
    }
#endif
}

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE
