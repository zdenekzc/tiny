
/* area.h */

#ifndef AREA_H
#define AREA_H

#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsItemGroup>
#include <QGraphicsRectItem>
#include <QGraphicsLineItem>

#include <QTabWidget>
#include <QToolBar>
#include <QVBoxLayout>
#include <QTreeWidgetItem>

#include "ifc.h"
#include "tree.h"

OPEN_NAMESPACE

class Tree;

class Area;
class Source;
class Target;
class AreaView;

/* ---------------------------------------------------------------------- */

class Area : public QGraphicsRectItem
{
   public:
      void addArea (Area * a);
      void addSource (Source * s);
      void addTarget (Target * t);

      Area * getAboveArea ();

  public:
      void updateConnections ();
      void updateTargets (Area * target_area);
      virtual QVariant itemChange (GraphicsItemChange change, const QVariant & value);

  protected:
      virtual void dragEnterEvent (QGraphicsSceneDragDropEvent * event);
      virtual void dropEvent (QGraphicsSceneDragDropEvent * event);

      virtual void mouseMoveEvent (QGraphicsSceneMouseEvent * event);
      virtual void mousePressEvent (QGraphicsSceneMouseEvent * event);
      virtual void mouseReleaseEvent (QGraphicsSceneMouseEvent * event);

  public:
      Area ();
};

/* ---------------------------------------------------------------------- */

class Circle : public QGraphicsEllipseItem
{
      void addSource (Source * s);
      void addTarget (Target * t);
};

/* ---------------------------------------------------------------------- */

class Source : public QGraphicsRectItem
{
   private:
      Target * target;

   private:
      QGraphicsItemGroup * group;
      qreal x1;
      qreal y1;
      QPen pen;
      void addLine (qreal x2, qreal y2);
      void horizLine (qreal x2);
      void vertLine (qreal y2);

   public:
      // int rel;

      Area * getArea ();
      Target * getTarget () { return target; }
      void setTarget (Target * t);
      void updateConnection ();

      Source ();
};

class Target : public QGraphicsRectItem
{
   public:
      // int rel;
      Area * getArea ();
      Target ();
};

/* ---------------------------------------------------------------------- */

class Scene : public QGraphicsScene
{
Q_OBJECT

public:
    explicit Scene (WindowIfc * window);

protected:
    void dragEnterEvent (QGraphicsSceneDragDropEvent *event) override;
    void dragMoveEvent(QGraphicsSceneDragDropEvent *event) override;
    void dropEvent (QGraphicsSceneDragDropEvent *event) override;

    void sceneBackground ();

    // bool event (QEvent * e) override;
public slots:
    void onSelectionChanged ();

private:
    WindowIfc * win;
    void createSourceAndTarget (Source * & source, Target * & target);
    void place (QGraphicsItem * tem, QGraphicsItem * location, QPointF point);
    void placeAtPoint (QGraphicsItem * item, QPointF point);

    void moveUp (QGraphicsItem * item);
    void moveDown (QGraphicsItem * item);
    void linkItem (QGraphicsItem * item, QPointF point);

    QPointF startPos;

protected:

    void contextMenuEvent (QGraphicsSceneContextMenuEvent * event) override;

    void mousePressEvent (QGraphicsSceneMouseEvent * event) override;
    void mouseReleaseEvent (QGraphicsSceneMouseEvent * event) override;

    void mouseDoubleClickEvent (QGraphicsSceneMouseEvent  *event) override;

private :
    int relCnt;

    // only for input/output
    QMap < int, int > renameMap;
    QMap < int, Source * > sourceMap;
    QMap < int, Target * > targetMap;
    QList < Source * > sourceList;
    QList < Target * > targetList;

public:
    void initInput ();
    int  renameRel (int orig_rel);
    void storeSource (Source * source);
    void storeTarget (Target * target);
    void completeInput ();
};

/* ---------------------------------------------------------------------- */

class AreaView : public QGraphicsView
{
   Q_OBJECT

   public:
       explicit AreaView (WindowIfc * window);
       // virtual ~ View ();

   private:
      void setup ();
      void setupToolbar ();
      void example ();

   private:
      WindowIfc * win;
      Scene * scene;

   private:
      void addArea (Area * a);

   public:
      Scene * getScene () { return scene; }

   public slots:
      void selectTool ();
      void resizeTool ();
      void connectTool ();

      void onSelectionChanged ();

   signals:
      void itemSelected (QGraphicsItem * item);
};

/* ---------------------------------------------------------------------- */

class AreaWidget : public QWidget, public NavigatorIfc
{
   private:
      WindowIfc * win;
      QTabWidget * palette;
      QToolBar * colorPage;
      QToolBar * toolPage;
      AreaView * view;
      QVBoxLayout* layout;

      void displayObject (QTreeWidgetItem * branch, QGraphicsItem * item);

   public:
      explicit AreaWidget (WindowIfc * window);
      Scene * getScene () { return view->getScene (); }
      QToolBar * getToolPage () { return toolPage; }

      void displayNavigator (Tree * tree) override;
};

/* ---------------------------------------------------------------------- */

class GraphTreeItem : public TreeItem
{
public:
    QGraphicsItem * obj_gra;

public:
    GraphTreeItem (QTreeWidget * parent, QString text = "");
    GraphTreeItem (QTreeWidgetItem * parent = nullptr, QString text = "");

    void showProperties (PropertyTable * prop) override;
    void storeProperty (QString name, QVariant value) override;
};

/* ---------------------------------------------------------------------- */

QGraphicsItem * itemFromTool (QString tool);

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all

#endif // AREA_H
