#ifndef PROPERTY_H
#define PROPERTY_H

#include <QTableWidget>
#if QT_VERSION >= 0x040400
   #include <QStyledItemDelegate>
#else
   #include <QItemDelegate>
#endif
#include <QGraphicsItem>

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QPushButton>

#include "ifc.h"

OPEN_NAMESPACE

class CmmBasic;
class PropertyItem;

/* ---------------------------------------------------------------------- */

class PropertyTable : public QTableWidget
{
Q_OBJECT
public:
    explicit PropertyTable (WindowIfc * p_win);
    void showProperties (TreeItem * item);

    void clearTable ();
    void prepareLines (int cnt) { }
    PropertyItem * addTableLine (QString name, QString value);
    PropertyItem * addVariant (QString name, QVariant value, QString tooltip = "");

    void addBool (QString name, bool value);
    void addInt (QString name, int value);
    void addDouble (QString name, double value);
    void addPointer (QString name, void * value);
    void addString (QString name, QString value);
    void addColor (QString name, QColor value);
    void addFont (QString name, QFont value);
    void addList (QString name, QStringList value);

    void addBasic (QString name, QString text, CmmBasic * value);

public slots:
    void onItemChanged (QTableWidgetItem * item);

private:
    WindowIfc * win;
    Tree * tree;
    TreeItem * tree_item;
    bool editable;

    void storeProperty (TreeItem * item, QString name, QVariant value);

public:
    Tree * getTree () { return tree; }
};

/* ---------------------------------------------------------------------- */

class PropertyItem : public QTableWidgetItem
{
public:
    CmmBasic * basic;
    PropertyItem () : basic (NULL) { }
};

/* ---------------------------------------------------------------------- */

class CustomEditor : public QWidget
{
Q_OBJECT
public:
      bool enable_checkbox;
      bool enable_list;
      bool enable_text;
      bool enable_numeric;
      bool enable_real;
      bool enable_dialog;
      bool enable_basic_dialog;
      bool enable_color_dialog;

      QStringList list_values;

      QCheckBox * check_box;
      QLineEdit * line_edit;
      QSpinBox * numeric_edit;
      QDoubleSpinBox * real_edit;
      QComboBox * combo_box;
      QPushButton * button;

      WindowIfc * win;
      PropertyTable * table;
      PropertyItem * node;
      CmmBasic * basic;

      CustomEditor (QWidget * parent) :
         QWidget (parent),
         enable_checkbox (false),
         enable_list (false),
         enable_text (false),
         enable_numeric (false),
         enable_real (false),
         enable_dialog (false),
         enable_basic_dialog (false),
         enable_color_dialog (false),

         check_box (NULL),
         line_edit (NULL),
         numeric_edit (NULL),
         real_edit (NULL),
         combo_box (NULL),
         button (NULL),

         win (NULL),
         table (NULL),
         node (NULL),
         basic (NULL)
      { }

public slots:
      void onDialogClick ();

};

/* ---------------------------------------------------------------------- */

class CustomDelegate : public
   #if QT_VERSION >= 0x040400
       QStyledItemDelegate
   #else
       QItemDelegate
   #endif
{
   public:
      virtual QWidget * createEditor
         (QWidget * parent,
          const QStyleOptionViewItem & option,
          const QModelIndex & index) const override;

      virtual void setEditorData
         (QWidget * param_editor,
          const QModelIndex & index) const override;

      virtual void setModelData
         (QWidget * param_editor,
          QAbstractItemModel * model,
          const QModelIndex & index) const override;

    /*
    virtual void updateEditorGeometry
       (QWidget * param_editor,
        const QStyleOptionViewItem & option,
        const QModelIndex &index) const override;

    virtual QSize sizeHint
       (const QStyleOptionViewItem & option,
        const QModelIndex & index) const override;
    */

    WindowIfc * win;
    PropertyTable * table;

    CustomDelegate (WindowIfc * p_win, Tree * p_tree, PropertyTable * p_table) :
       #if QT_VERSION >= 0x040400
           QStyledItemDelegate (p_table),
       #else
           QItemDelegate (p_table),
       #endif
       win (p_win),
       table (p_table)
       { }
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

#endif // PROPERTY_H
