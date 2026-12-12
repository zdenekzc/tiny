
/* area.cc */

#include "area.h"
#include "colorbutton.h"
#include "toolbutton.h"

#include <QGraphicsSceneDragDropEvent>
#include <QMimeData>
#include <QBitmap>
#include <QMenu>

#include <cassert>

#include "prop.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

Area::Area ()
{
   setRect (0, 0, 100, 100);

   setFlag (QGraphicsItem::ItemIsMovable);
   setFlag (QGraphicsItem::ItemIsSelectable);
   #ifdef QT_4_6
      setFlag (QGraphicsItem::ItemSendsScenePositionChanges);
   #endif

   setAcceptDrops (true);
}

Area * Area::getAboveArea ()
{
    return dynamic_cast < Area * > (parentItem ());
}

void Area::addArea (Area * a)
{
    assert (a != NULL);
    a->setParentItem (this);
}

void Area::addSource (Source * s)
{
    assert (s != NULL);
    s->setParentItem (this);
}

void Area::addTarget (Target * t)
{
    assert (t != NULL);
    t->setParentItem (this);
}

/* ---------------------------------------------------------------------- */

Source::Source ()
{
   // rel = 0;
   target = NULL;
   group = NULL;

   setRect (0, 0, 10, 10);
   setPen (QPen (Qt::red));
   setBrush (QBrush (Qt::green));
   setFlag (QGraphicsItem::ItemIsMovable);
   setFlag (QGraphicsItem::ItemIsSelectable);
}

void Source::setTarget (Target * t)
{
    target = t;
}

Area * Source::getArea ()
{
    return dynamic_cast < Area * > (parentItem ());
}

/* ---------------------------------------------------------------------- */

Target::Target ()
{
   // rel = 0;
   setRect (0, 0, 10, 10);
   setPen (QPen (Qt::red));
   setBrush (QBrush (Qt::yellow));
   setFlag (QGraphicsItem::ItemIsMovable);
   setFlag (QGraphicsItem::ItemIsSelectable);
}

Area * Target::getArea ()
{
    return dynamic_cast < Area * > (parentItem ());
}

/* ---------------------------------------------------------------------- */

void Source::addLine (qreal x2, qreal y2)
{
   if (x1 != x2 || y1 != y2)
   {
      QGraphicsLineItem * line = new QGraphicsLineItem;
      line->setLine (x1, y1, x2, y2);
      // line->setPen (QPen (Qt::red));
      line->setPen (pen);
      line->setParentItem (group);

      x1 = x2;
      y1 = y2;
   }
}

void Source::horizLine (qreal x2)
{
   addLine (x2, y1);
}

void Source::vertLine (qreal y2)
{
   addLine (x1, y2);
}

void Source::updateConnection ()
{
   // delete previous group
   if (group != NULL)
   {
      delete group;
      group = NULL;
   }

   // create new group
   group = new QGraphicsItemGroup;
   #ifdef QT_4_6
      group->setFlag (QGraphicsItem::ItemHasNoContents);
   #endif

   QPointF pt1 = this->mapToScene (this->rect().center ());
   QPointF pt2 = target->mapToScene (target->rect().center ());

   Area * a1 = this->getArea ();
   QRectF r1 = a1->rect();
   QPointF tr1 = a1->mapToScene (r1.topRight());
   QPointF br1 = a1->mapToScene (r1.bottomRight());
   qreal src_right = tr1.x();
   qreal src_top = tr1.y();
   qreal src_bottom = br1.y();

   Area * a2 = target->getArea ();
   QRectF r2 = a2->rect();
   QPointF tr2 =a2->mapToScene (r2.topRight());
   QPointF br2 = a2->mapToScene (r2.bottomRight());
   qreal tgt_right = tr2.x();
   qreal tgt_top = tr2.y();
   qreal tgt_bottom = br2.y();

   this->x1 = pt1.x();
   this->y1 = pt1.y();

   qreal x2 = pt2.x();
   qreal y2 = pt2.y();

   pen = QPen (Qt::red);

   const int delta = 20;

   if (x1 + 2*delta < x2)
   {
      qreal x = (x1 + x2) / 2;
      horizLine (x); // half way in horizontal direction

      vertLine (y2);
      horizLine (x2);
   }
   else
   {
      // real target
      qreal x3 = x2;
      qreal y3 = y2;

      // point behind target
      x2 -= delta;
      // y2 -= delta;

      horizLine (x1+delta); // small starting line

      qreal y = (y1 + y2) / 2;

      if (src_bottom + delta <= tgt_top)
      {
         qreal y = (src_bottom + tgt_top)/2;
         vertLine (y); // half way in vertical direction
         horizLine (x2); // line in horizontal direction
      }

      else if (tgt_bottom + delta <= src_top)
      {
         qreal y = (tgt_bottom + src_top)/2;
         vertLine (y); // half way in vertical direction
         horizLine (x2); // line in horizontal direction
      }

      else if (y1 < y2)
      {
         // go below target
         if (tgt_right > src_right)
            horizLine (tgt_right + delta);
         else
            horizLine (src_right + delta);
         vertLine (tgt_bottom + delta);
         horizLine (x2);
      }

      else
      {
         // go above target
         if (tgt_right > src_right)
            horizLine (tgt_right + delta);
         else
            horizLine (src_right + delta);
         vertLine (tgt_top - delta);
         horizLine (x2);
      }

      // to center of target
      vertLine (y3);
      horizLine (x3);
   }

   QGraphicsScene * scn = this->scene ();
   if (scn != NULL)
      scn->addItem (group);
}

void Area::updateConnections ()
{
   #if QT_VERSION < 0x040400
      QList < QGraphicsItem * > list = children ();
   #else
      QList < QGraphicsItem * > list = childItems ();
   #endif
   int cnt = list.count ();
   for (int inx = 0 ; inx < cnt ; inx ++)
   {
      QGraphicsItem * item = list [inx];

      Source * source = dynamic_cast < Source * > (item);
      if (source != NULL)
          source->updateConnection ();

      Area * area = dynamic_cast < Area * > (item);
      if (area != NULL)
          area->updateConnections ();
   }
}

void Area::updateTargets (Area * target_area)
{
   #if QT_VERSION < 0x040400
      QList < QGraphicsItem * > list = children ();
   #else
      QList < QGraphicsItem * > list = childItems ();
   #endif
   int cnt = list.count ();
   for (int inx = 0 ; inx < cnt ; inx ++)
   {
      QGraphicsItem * item = list [inx];

      Source * source = dynamic_cast < Source * > (item);
      if (source != NULL)
      {
         Target * target = source->getTarget ();
         if (target != NULL && target->getArea () == target_area)
            source->updateConnection ();
      }

      Area * area = dynamic_cast < Area * > (item);
      if (area != NULL)
      {
         area->updateTargets (target_area);
      }
   }
}

QVariant Area::itemChange (GraphicsItemChange change, const QVariant & value)
{
   if (change == ItemPositionChange)
   {
       #if QT_VERSION < 0x040400
          QList < QGraphicsItem * > list = children ();
       #else
          QList < QGraphicsItem * > list = childItems ();
       #endif
       int cnt = list.count ();
       for (int inx = 0 ; inx < cnt ; inx ++)
       {
          QGraphicsItem * item = list [inx];

          // update connections with source in this area
          Source * source = dynamic_cast < Source * > (item);
          if (source != NULL)
              source->updateConnection ();
       }

       // update connections with targets in this area
       Area * a = this;
       Area * above = a->getAboveArea ();
       while (above != NULL)
       {
          a = above;
          above = a->getAboveArea ();
       }

       a->updateTargets (this);
   }

   return QGraphicsItem::itemChange (change, value);
}

/* ---------------------------------------------------------------------- */

void Area::dragEnterEvent (QGraphicsSceneDragDropEvent * event)
{
   const QMimeData * mime = event->mimeData ();

   if (mime->hasColor () ||
       mime->hasFormat ("application/x-qview-area") ||
       mime->hasFormat ("application/x-qview-sub-area")||
       mime->hasFormat ("application/x-qview-source") ||
       mime->hasFormat ("application/x-qview-target") ||
       mime->hasFormat ("application/x-qview-field") ||
       mime->hasFormat ("application/x-qview-shape"))
   {
       event->setAccepted (true);
   }
   else
   {
       event->setAccepted (false);
   }
 }

void Area::dropEvent (QGraphicsSceneDragDropEvent * event)
{
   const QMimeData * mime = event->mimeData ();

   if (mime->hasColor())
   {
      // QColor c = qVariantValue<QColor> (event->mimeData()->colorData());
      QColor c = event->mimeData()->colorData().value<QColor>();
      setBrush (c);
   }
   #if 0
   else if (mime->hasFormat ("application/x-qview-shape"))
   {
      ShapePaletteItem * source = dynamic_cast <ShapePaletteItem *> (event->source());
      if (source != NULL)
      {
         QGraphicsItem * shape = source->createShape ();
         if (shape != NULL)
         {
            shape->setParentItem (this);
            shape->setPos (event->scenePos() - this->scenePos());
         }
      }
   }
   #endif
   else if (mime->hasFormat ("application/x-qview-area"))
   {
      Area * item = new Area;
      item->setPen (QColor (Qt::green));
      item->setBrush (QColor (Qt::yellow));
      item->setToolTip ("Cecko");

      item->setPos (event->scenePos() - this->scenePos());
      addArea (item);
   }
   else if (mime->hasFormat ("application/x-qview-sub-area"))
   {
      Area * item = new Area;
      item->setToolTip ("orange");
      item->setPen (QColor (Qt::red));
      item->setBrush (QColor ("orange"));
      item->setRect (10, 10, 80, 20);

      item->setPos (event->scenePos() - this->scenePos());
      addArea (item);
   }
   else if (mime->hasFormat ("application/x-qview-source"))
   {
       Source * item = new Source ();
       item->setPos (event->scenePos ());
       addSource (item);
   }
   else if (mime->hasFormat ("application/x-qview-target"))
   {
       Target * item = new Target ();
       item->setPos (event->scenePos() - this->scenePos());
       addTarget (item);
   }
   #if 0
   else if (mime->hasFormat ("application/x-qview-field"))
   {
      QString tag = mime->data ("application/x-qview-field");
      Field * field = NULL;

      if (tag == "bool") field = new BoolField;
      else if (tag == "int") field = new IntField;
      else if (tag == "long") field = new LongField;
      else if (tag == "float") field = new FloatField;
      else if (tag == "double") field = new DoubleField;
      else if (tag == "string") field = new Field;

      if (field != NULL)
      {
         insertLastField (field);
      }
   }
   #endif
 }

/* ---------------------------------------------------------------------- */

QPointF apos;
QRectF  arec;

void Area::mouseMoveEvent (QGraphicsSceneMouseEvent * event)
{
   QGraphicsRectItem::mouseMoveEvent (event);
   QPointF bpos = event->scenePos ();
   QRectF brec = arec;
   brec.adjust (0, 0, bpos.x()-apos.x(), bpos.y()-apos.y());
}

void Area::mousePressEvent (QGraphicsSceneMouseEvent * event)
{
   QGraphicsRectItem::mousePressEvent (event);
   apos = event->scenePos ();
   arec = this->rect();
}

void Area::mouseReleaseEvent (QGraphicsSceneMouseEvent * event)
{
   QGraphicsRectItem::mouseReleaseEvent (event);
}

/* ---------------------------------------------------------------------- */

Scene::Scene (WindowIfc * window) :
    win (window),
    relCnt (0)
{
    #if QT_VERSION >= 0x040300
       // connect (this, &QGraphicsScene::selectionChanged, this, &Scene::onSelectionChanged);
       connect (this, SIGNAL (selectionChanged ()), this, SLOT (onSelectionChanged ()));
    #endif
    sceneBackground ();
}

void Scene::sceneBackground ()
{
    const int n = 16;
    QBitmap texture (n, n);
    texture.clear ();

    QPainter painter (&texture);
    painter.drawLine (0, 0, n-1, 0);
    painter.drawLine (0, 0, 0, n-1);
    // painter.drawLine (0, 0, n-1, n-1);
    // painter.drawLine (0, n-1, n-1, 0);
    painter.end ();

    QBrush brush ("cornflowerblue");
    brush.setTexture (texture);
    setBackgroundBrush (brush);
}

void Scene::onSelectionChanged ()
{
    // win->showInfo ("SELECTION");
    QList<QGraphicsItem *> list = selectedItems ();
    // if (list.count () == 1)
    //     win->showProperties (list [0]);
}

/*
bool Scene::event (QEvent * e)
{
    if (e->type () == QEvent::GraphicsSceneMove)
        win->showInfo ("MOVE");

    return QGraphicsScene::event (e);
}
*/

void Scene::dragEnterEvent (QGraphicsSceneDragDropEvent * event)
{
    const QMimeData * data = event->mimeData();
    event->setAccepted (data->hasColor() || data->hasFormat (toolFormat));
}

void Scene::dragMoveEvent (QGraphicsSceneDragDropEvent * event)
{
    // important
}

void Scene::dropEvent (QGraphicsSceneDragDropEvent *event)
{
    const QMimeData * data = event->mimeData();
    if (data->hasColor())
    {
        QColor color = data->colorData().value <QColor> ();
        QPointF pos = event->scenePos ();
        #if QT_VERSION < 0x050000
           QGraphicsItem * item = itemAt (pos);
        #else
           QGraphicsItem * item = itemAt (pos, QTransform ());
        #endif
        if (item == nullptr)
        {
            QBrush brush = backgroundBrush();
            brush.setColor (color);
            setBackgroundBrush (brush);
        }
        else if (QAbstractGraphicsShapeItem * shape = dynamic_cast < QAbstractGraphicsShapeItem * > (item))
        {
            if (event->proposedAction() == Qt::CopyAction) // Ctrl Mouse
                shape->setPen (color);
            else
                shape->setBrush (color);
        }
        else if (QGraphicsLineItem * line = dynamic_cast < QGraphicsLineItem * > (item))
        {
            QPen pen = line->pen ();
            pen.setColor (color);
            line->setPen (pen);
        }
    }
    else if (data->hasFormat (toolFormat))
    {
        QString tool = data->data (toolFormat);
        QGraphicsItem * item = itemFromTool (tool);

        QPointF p = event->scenePos ();
        #if QT_VERSION < 0x050000
           QGraphicsItem * target = itemAt (p);
        #else
           QGraphicsItem * target = itemAt (p, QTransform ());
        #endif

        if (target == nullptr)
        {
           addItem (item);
           item->setPos (p);
        }
        else
        {
           item->setParentItem (target);
           p = target->mapFromScene (p);
           item->setPos (p);
        }

        // win->refreshTree ();
    }
}

/* ---------------------------------------------------------------------- */

#if 1
QGraphicsItem * itemFromTool (QString tool)
{
    QGraphicsItem * result = nullptr;

    if (tool == "rectangle")
    {
        result = new Area;
    }
    else if (tool == "ellipse")
    {
        result = new Circle;
    }

    #ifdef USE_PANEL
    else
    {
       result = createComponent (tool);
    }
    #endif

    /*
    {
        TypeDesc * desc = findDescription (tool);
        if (desc != nullptr)
           result = desc->createItem ();
    }
    */

    /*
    if (result != nullptr)
    {
       result->setFlags (QGraphicsItem::ItemIsMovable  | QGraphicsEllipseItem::ItemIsSelectable);
    }
    */

    return result;
}

void Scene::createSourceAndTarget (Source * & source, Target * & target)
{
    source = new Source ();
    target = new Target ();

    source->setTarget (target);

    // source->line = line;
    // source->target = target;
    // target->source = source;

    // relCnt ++;
    // source->rel = relCnt;
    // target->rel = relCnt;

    source->setToolTip ("source");
    target->setToolTip ("target");
    // line->setToolTip ("line");
}

void Scene::place (QGraphicsItem * item, QGraphicsItem * location, QPointF point)
{
    if (location != nullptr)
    {
        point = location->mapFromScene (point);
        item->setPos (point);
        item->setParentItem (location);
    }
    else
    {
        item->setPos (point);
        this->addItem (item);
    }
}

void Scene::placeAtPoint (QGraphicsItem * item, QPointF point)
{
    #if QT_VERSION < 0x050000
       QGraphicsItem * location = itemAt (point);
    #else
       QGraphicsItem * location = itemAt (point, QTransform ());
    #endif
    place (item, location, point);
}
#endif

/* ---------------------------------------------------------------------- */

void Scene::contextMenuEvent (QGraphicsSceneContextMenuEvent * event)
{
    QPointF point = event->scenePos ();
    #if QT_VERSION < 0x050000
       QGraphicsItem * location = itemAt (point);
    #else
       QGraphicsItem * location = itemAt (point, QTransform ());
    #endif
    if (location != nullptr)
    {
        QMenu * menu = new QMenu ();
        #if QT_VERSION >= 0x050500
           menu->addAction ("move up", [=] { moveUp (location); });
           menu->addAction ("move down", [=] { moveDown (location); });
           menu->addAction ("link", [=] { linkItem (location, point); });
        #endif
        #ifdef USE_PANEL
           if (Panel * panel = dynamic_cast < Panel * > (location))
           {
              panel->contextMenu (menu);
           }
        #endif
        menu->exec (QCursor::pos());
    }
}

void Scene::moveUp (QGraphicsItem * item)
{
    item->setZValue (item->zValue() + 1);
}

void Scene::moveDown (QGraphicsItem * item)
{
    item->setZValue (item->zValue() - 1);
}

void Scene::linkItem (QGraphicsItem * item, QPointF point)
{
    QGraphicsItem * result = nullptr;
    QList <QGraphicsItem *> item_list = items (point);
    int cnt = item_list.count ();
    for (int inx = 0; inx < cnt; inx ++)
    {
        QGraphicsItem * t = item_list [inx];
        if (t != item && result == nullptr)
            result = t;
    }
    if (result != nullptr)
    {
        QPointF pos = QPointF (0, 0);
        pos = result->mapFromItem (item, pos);
        item->setParentItem (result);
        item->setPos (pos);
    }
}

/* ---------------------------------------------------------------------- */

#if QT_VERSION < 0x050000
   const Qt::MouseButton MiddleButton = Qt::MidButton;
#else
   const Qt::MouseButton MiddleButton = Qt::MiddleButton;
#endif


void Scene::mousePressEvent (QGraphicsSceneMouseEvent * event)
{
    Qt::MouseButton button = event->button () ;
    Qt::KeyboardModifiers modif = event->modifiers ();
    if (button == MiddleButton || button == Qt::LeftButton && modif == Qt::SHIFT)
    {
       startPos = event->scenePos();
    }
    else
    {
       QGraphicsScene::mousePressEvent (event);
    }
}

void Scene::mouseReleaseEvent (QGraphicsSceneMouseEvent * event)
{
    Qt::MouseButton button = event->button () ;
    Qt::KeyboardModifiers modif = event->modifiers ();
    if (button == MiddleButton || button == Qt::LeftButton && modif == Qt::SHIFT)
    {
        QPointF stopPos = event->scenePos();

        Source * source;
        Target * target;
        createSourceAndTarget (source, target);
        placeAtPoint (source, startPos);
        placeAtPoint (target, stopPos);
        // target->updateConnections ();

        // win->refreshTree ();
    }
    else
    {
        QGraphicsScene::mouseReleaseEvent (event);
    }
}

void Scene::mouseDoubleClickEvent (QGraphicsSceneMouseEvent * event)
{
    /*
    QPointF point = event->scenePos ();
    QGraphicsItem * location = itemAt (point, QTransform ());

    for (QGraphicsItem * item : selectedItems ())
        item->setSelected (false);

    if (location != nullptr)
        location->setSelected (true);
    */
}

/* ---------------------------------------------------------------------- */

#if 0
void Scene::initInput ()
{
   renameMap.clear ();
   sourceMap.clear ();
   targetMap.clear ();
   sourceList.clear ();
   targetList.clear ();
}

int Scene::renameRel (int orig_rel)
{
    int rel = 0;
    if (orig_rel != 0)
    {
        if (renameMap.contains(orig_rel))
        {
            rel = renameMap [orig_rel];
        }
        else
        {
            relCnt ++;
            rel = relCnt;
            renameMap [orig_rel] = rel;
        }
    }
    return rel;
}

void Scene::storeSource (Source * source)
{
    source->rel = renameRel (source->rel);
    if (source->rel != 0)
       sourceMap [source->rel] = source;
    sourceList.append (source);
}

void Scene::storeTarget (Target * target)
{
    target->rel = renameRel (target->rel);
    if (target->rel != 0)
       targetMap [target->rel] = target;
    targetList.append (target);
}

void Scene::completeInput ()
{
    for (Source * s : sourceList)
        if (targetMap.contains(s->rel))
            s->target = targetMap [s->rel];

    for (Target * t : targetList)
        if (sourceMap.contains(t->rel))
            t->source = sourceMap [t->rel];

    for (Source * s : sourceList)
        for (QGraphicsItem * item : s->childItems ())
            if (ConnectionLine * line = dynamic_cast <ConnectionLine *> (item))
            {
                s->line = line;
                if (s->target != nullptr)
                   s->target->updateLine ();
            }

    renameMap.clear ();
    sourceMap.clear ();
    targetMap.clear ();
    sourceList.clear ();
    targetList.clear ();
}
#endif

/* ---------------------------------------------------------------------- */

AreaView::AreaView (WindowIfc * window) :
   QGraphicsView (window),
   win (window),
   scene (NULL)
{
   setup ();
}

/* ---------------------------------------------------------------------- */

void AreaView::setup ()
{
   /* graphics view */

   scene = new Scene (win);
   scene->setSceneRect (0, 0, 800, 600);
   this->setScene (scene);

   // scene->addText ("Hello, world!");
   // scene->addRect (QRectF (1, 1, 100, 80), QPen (Qt::red), QBrush (Qt::lightGray));

   /* background */

   const int n = 16;
   QBitmap texture (n, n);
   texture.clear ();

   QPainter painter (& texture);
   painter.drawLine (0, 0, n-1, 0);
   painter.drawLine (0, 0, 0, n-1);

   QBrush brush (QColor ("cornflowerblue"));
   brush.setTexture (texture);
   scene->setBackgroundBrush (brush);

   /* plane */

   /*
   plane = new Area;
   plane->topLevel = true;
   plane->setPen (QPen (Qt::NoPen));
   plane->setBrush (QBrush (Qt::NoBrush));
   #if QT_VERSION < 0x050f00
      plane->setFlags (0);
   #else
      plane->setFlags (QGraphicsItem::GraphicsItemFlags ());
   #endif
   plane->setRect (10, 10, 630, 470);
   scene->addItem (plane);
   */

   /* connect */

   #if QT_VERSION >= 0x040300
   connect (scene, SIGNAL(selectionChanged()), SLOT(onSelectionChanged()));
   #endif

   /* initialization */

   example ();
}

/* ---------------------------------------------------------------------- */

void AreaView::selectTool ()
{
   this->setCursor (Qt::ArrowCursor);
}

void AreaView::resizeTool ()
{
   this->setCursor (Qt::SizeAllCursor);
}

void AreaView::connectTool ()
{
   // this->setCursor (Qt::DragLinkCursor);
   this->setCursor (Qt::PointingHandCursor);
}

/* ---------------------------------------------------------------------- */

void AreaView::onSelectionChanged ()
{
   QList <QGraphicsItem * > list = scene->selectedItems ();
   if (list.count() == 1)
   {
       QGraphicsItem * item = list.at (0);
       emit itemSelected (item);
   }
}
/* ---------------------------------------------------------------------- */

void AreaView::addArea (Area * a)
{
    assert (a != NULL);
    scene->addItem (a);
}

/* ---------------------------------------------------------------------- */

void AreaView::example ()
{
   Area * a = new Area;
   a->setPen (QPen (Qt::green));
   a->setBrush (Qt::yellow);
   a->setPos (10, 10);
   a->setToolTip ("Acko");

   /*
   ListField * f = new ListField;
   f->setName ("size");
   f->setValue ("small");
   f->list << "small" << "medium" << "large";
   a->addField (f);

   Field * f2 = new Field;
   f2->setName ("color");
   f2->setValue ("blue");
   a->addField (f2);
   */

   Source * a_source = new Source;
   a_source->setPos (90, 0);
   a->addSource (a_source);

   Target * a_target = new Target;
   a->addTarget (a_target);

   Area * b = new Area;
   b->setPen (QPen (Qt::red));
   b->setBrush (QColor ("cornflowerblue"));
   b->setToolTip ("Becko");
   b->setPos (320, 10);

   Target * b_target = new Target;
   b->addTarget (b_target);

   Source * b_source = new Source;
   b_source->setPos (90, 0);
   b->addSource (b_source);

   a_source->setTarget (b_target);

   #if 0
   b_source->setTarget (a_target);
   #endif

   Area * s = new Area;
   s->setPen (QPen (Qt::red));
   s->setBrush (QColor ("orange"));
   s->setToolTip ("Subitem");
   s->setRect (10, 10, 80, 20);
   a->addArea (s);

   Area * t = new Area;
   t->setPen (QPen (Qt::red));
   t->setBrush (QColor ("orange"));
   t->setToolTip ("Subitem 2");
   t->setRect (10, 10, 80, 20);
   b->addArea (t);

   #if 0
   Area * u = new Area;
   u->setTitle ("lime");
   u->setPen (QPen (Qt::red));
   u->setBrush (QColor ("lime"));
   u->setToolTip ("Subitem 3");
   u->setRect (10, 40, 80, 20);
   b->addArea (u);

   Area * v = new Area;
   v->setTitle ("green");
   v->setPen (QPen (Qt::red));
   v->setBrush (QColor ("green"));
   v->setToolTip ("Subitem 3");
   v->setRect (10, 70, 80, 20);
   b->addArea (v);
   #endif

   addArea (a);
   addArea (b);
   this->centerOn (a);
}

/* ---------------------------------------------------------------------- */

QGraphicsItem * ellipse ()
{
    QGraphicsEllipseItem * item = new QGraphicsEllipseItem;
    item->setRect (0, 0, 100, 50);
    item->setPen (QColor (Qt::blue));
    item->setBrush (QBrush (Qt::yellow));
    item->setFlag (QGraphicsItem::ItemIsMovable);
    item->setFlag (QGraphicsItem::ItemIsSelectable);
    return item;
};

QGraphicsItem * triangle ()
{
    QGraphicsPolygonItem * item = new QGraphicsPolygonItem;
    QPolygonF polygon;
    polygon << QPointF (25, 0);
    polygon << QPointF (0,  50);
    polygon << QPointF (50, 50);
    item->setPolygon (polygon);

    item->setPen (QColor (Qt::red));
    item->setBrush (QBrush (Qt::green));
    item->setFlag (QGraphicsItem::ItemIsMovable);
    item->setFlag (QGraphicsItem::ItemIsSelectable);
    return item;
};

QGraphicsItem * wave ()
{
    QGraphicsPathItem * item = new QGraphicsPathItem;
    QPainterPath path;
    path.cubicTo (QPointF (50, 0), QPointF (0,  50), QPointF (50, 50));
    item->setPath (path);

    item->setPen (QColor ("brown"));
    QLinearGradient brush (QPointF (0, 0), QPointF (50,  50));
    brush.setColorAt (0, "yellow");
    brush.setColorAt (1, "orange");
    item->setBrush (brush);
    item->setFlag (QGraphicsItem::ItemIsMovable);
    item->setFlag (QGraphicsItem::ItemIsSelectable);
    return item;
};

/* ---------------------------------------------------------------------- */

AreaWidget::AreaWidget (WindowIfc * window) :
   QWidget (window),
   win (window)
{
   palette = new QTabWidget (this);

   colorPage = new QToolBar (this);
   addColorButtons (colorPage);
   palette->addTab (colorPage, "Colors");

   toolPage = new QToolBar (this);
   // addToolButtons (toolPage);
   palette->addTab (toolPage, "Tools");

   view = new AreaView (win);

   layout = new QVBoxLayout (this);
    #if QT_VERSION < 0x050000
       layout->setMargin (0);
    #else
       layout->setContentsMargins (0, 0, 0, 0);
    #endif
   layout->addWidget (palette);
   layout->addWidget (view);
   setLayout (layout);
}

/* ---------------------------------------------------------------------- */

void AreaWidget::displayNavigator (Tree * tree)
{
   QTreeWidgetItem * branch = tree->invisibleRootItem ();
   QGraphicsScene * scene = view->getScene();
   QList <QGraphicsItem *> item_list = scene->items (Qt::AscendingOrder);
   int cnt = item_list.count ();
   for (int inx = 0; inx < cnt; inx ++)
   {
      QGraphicsItem * item = item_list [inx];
      if (item->parentItem() == nullptr)
           displayObject (branch, item);
   }
}

void AreaWidget::displayObject (QTreeWidgetItem * branch, QGraphicsItem * item)
{
   GraphTreeItem * node = new GraphTreeItem (branch);

   QString text = item->toolTip();
   if (text == "")
      text = "graphics item";
      text = item->toolTip ();

   /*
   Area * area = dynamic_cast <Area * > (item);
   if (area != nullptr)
       text = area->title;
   */

   branch->setText (0, text);
   node->obj_gra = item;

   #if QT_VERSION >= 0x040400
    QList <QGraphicsItem *> item_list = item->childItems ();
    int cnt = item_list.count ();
    for (int inx = 0; inx < cnt; inx ++)
    {
       QGraphicsItem * child_item = item_list [inx];
       displayObject (node, child_item);
    }
   #endif
}

/* ---------------------------------------------------------------------- */

void showGraphicsProperties (PropertyTable * prop, QGraphicsItem * item)
{
    if (item != NULL)
    {
        prop->addString ("tooltip", item->toolTip());
        prop->addInt ("x", item->x());
        prop->addInt ("y", item->y());

        if (QAbstractGraphicsShapeItem * shape = dynamic_cast < QAbstractGraphicsShapeItem * > (item))
        {
            prop->addColor ("pen", shape->pen().color() );
            prop->addColor ("brush", shape->brush().color() );

            if (QGraphicsRectItem * r = dynamic_cast < QGraphicsRectItem * > (shape))
            {
               prop->addInt ("width", r->rect().width() );
               prop->addInt ("height", r->rect().height() );
            }

            if (QGraphicsEllipseItem * e = dynamic_cast < QGraphicsEllipseItem * > (shape))
            {
               prop->addInt ("width", e->rect().width() );
               prop->addInt ("height", e->rect().height() );
            }
        }
        if (QGraphicsLineItem * e = dynamic_cast < QGraphicsLineItem * > (item))
        {
           prop->addColor ("pen", e->pen().color() );
           prop->addInt ("width", e->line().dx() );
           prop->addInt ("height", e->line().dy() );
        }
    }
}

/* ---------------------------------------------------------------------- */

void storeGraphicsProperty (QGraphicsItem * item, QString name, QVariant value)
{
    if (name == "tooltip") item->setToolTip (value.toString ());
    #if QT_VERSION >= 0x040600
    if (name == "x") item->setX (value.toInt ());
    if (name == "y") item->setY (value.toInt ());
    #endif

    if (QAbstractGraphicsShapeItem * shape = dynamic_cast < QAbstractGraphicsShapeItem * > (item))
    {
        if (name == "pen")
        {
           QColor color = value.value <QColor> ();
           shape->setPen (color);
        }

        if (name == "brush")
        {
            QColor color = value.value <QColor> ();
            shape->setBrush (color);
        }

        if (QGraphicsRectItem * e = dynamic_cast < QGraphicsRectItem * > (shape))
        {
            if (name == "width")
            {
               QRectF r = e->rect ();
               r.setWidth (value.toInt ());
               e->setRect (r);
            }
            if (name == "height")
            {
               QRectF r = e->rect ();
               r.setHeight (value.toInt ());
               e->setRect (r);
            }
        }

        if (QGraphicsEllipseItem * e = dynamic_cast < QGraphicsEllipseItem * > (shape))
        {
           if (name == "width")
           {
              QRectF r = e->rect ();
              r.setWidth (value.toInt ());
              e->setRect (r);
           }
           if (name == "height")
           {
              QRectF r = e->rect ();
              r.setHeight (value.toInt ());
              e->setRect (r);
           }
        }
    }

    if (QGraphicsLineItem * e = dynamic_cast < QGraphicsLineItem * > (item))
    {
       if (name == "pen")
       {
           QColor color = value.value <QColor> ();
           e->setPen (color);
       }
       if (name == "width")
       {
          QLineF r = e->line ();
          int w = value.toInt ();
          e->setLine (0, 0, w, r.y2 ());
       }
       if (name == "height")
       {
          QLineF r = e->line ();
          int h = value.toInt ();
          e->setLine (0, 0, r.x2 (), h);
       }
    }
}

/* ---------------------------------------------------------------------- */

GraphTreeItem::GraphTreeItem(QTreeWidget * parent, QString text) :
   TreeItem (parent, text),
   obj_gra (nullptr)
{ }

GraphTreeItem::GraphTreeItem (QTreeWidgetItem * parent, QString text) :
   TreeItem (parent, text),
   obj_gra (nullptr)
{ }

void GraphTreeItem::showProperties (PropertyTable * prop)
{
   prop->addPointer ("obj_gra", obj_gra);
   showGraphicsProperties (prop, obj_gra);
}

void GraphTreeItem::storeProperty (QString name, QVariant value)
{
   storeGraphicsProperty (obj_gra, name, value);
}

/* ---------------------------------------------------------------------- */

#if 0

/*
int sourceCount (QGraphicsItem * top)
{
    int cnt = 0;
    for (QGraphicsItem * item : top->childItems())
    {
        Source * src = dynamic_cast < Source * > (item);
        if (src != nullptr && src->target != nullptr)
            cnt ++;
    }
    return cnt;
}
*/

int targetCount (QGraphicsItem * top)
{
    int cnt = 0;
    for (QGraphicsItem * item : top->childItems())
    {
        Target * target = dynamic_cast < Target * > (item);
        if (target != nullptr && target->source != nullptr)
            cnt ++;
    }
    return cnt;
}

typedef QList <QGraphicsItem *> ItemList;

ItemList targetList (QGraphicsItem * start)
{
    ItemList result;
    for (QGraphicsItem * item : start->childItems())
    {
        Source * src = dynamic_cast < Source * > (item);
        if (src != nullptr && src->target != nullptr)
        {
            QGraphicsItem * stop = src->target->parentItem ();
            if (stop != nullptr)
               result << stop;
        }
    }
    return result;
}

QGraphicsLineItem * findLine (QGraphicsItem * start, QGraphicsItem * stop)
{
    QGraphicsLineItem * line = nullptr;
    for (QGraphicsItem * item : start->childItems())
    {
        Source * src = dynamic_cast < Source * > (item);
        if (src != nullptr && src->target != nullptr)
        {
            if (src->target->parentItem() == stop)
               line = src->line;
        }
    }
    return line;
}

/*
bool transferData0 (QObject * source, QObject * target)
{
    bool ok = false;
    DataPanel * source_panel = dynamic_cast < DataPanel * > (source);
    DataPanel * target_panel = dynamic_cast < DataPanel * > (target);
    if (source_panel != nullptr && target_panel != nullptr)
    {
        DataCollection data;
        data = source_panel->sendData ();
        target_panel->receiveData (data);
        ok = true;
    }
    return ok;
}
*/

bool transferData (QObject * source, QObject * target)
{
    bool ok = false;

    const QMetaObject * src_cls = source->metaObject();
    QByteArray send_signature = QMetaObject::normalizedSignature ("sendData ()");
    int send_inx = src_cls->indexOfMethod (send_signature);

    const QMetaObject * target_cls = target->metaObject();
    QByteArray receive_signature = QMetaObject::normalizedSignature ("receiveData (DataCollection)");
    int receive_inx = target_cls->indexOfMethod (receive_signature);

    if (send_inx >= 0 && receive_inx >= 0)
    {
       QMetaMethod send_func  = src_cls->method (send_inx);
       QMetaMethod receive_func  = target_cls->method (receive_inx);

       // put ("SEND");
       DataCollection value;
       ok = send_func.invoke (source, Q_RETURN_ARG (DataCollection, value));
       if (ok)
       {
           // put ("TITLE " + value.title);
           // put ("RECEIVE");
           ok = receive_func.invoke (target, Q_ARG (DataCollection, value));
           /*
           if (ok)
           {
               put ("RESULT " + value.title);
           }
           */
       }
    }
    return ok;
}

void transferItem (QGraphicsItem * item, ItemList & visited)
{
    for (QGraphicsItem * next : targetList (item))
    {
        if (! visited.contains (next))
        {
            visited << next;
            QObject * item_obj = dynamic_cast < QObject * > (item);
            QObject * next_obj = dynamic_cast < QObject * > (next);
            if (item_obj != nullptr && next_obj != nullptr)
            {
                bool ok = transferData (item_obj, next_obj);
                if (ok)
                {
                   QGraphicsLineItem * line = findLine (item, next);
                   if (line != nullptr)
                       line->setPen (QColor ("lime"));
                   transferItem (next, visited);
                }
            }
        }
    }
}

void transfer (QGraphicsScene * scene)
{
    ItemList visited;
    for (QGraphicsItem * start : scene->items())
        if (start->parentItem () == nullptr)
            if (targetCount (start) == 0)
                transferItem (start, visited);
}

void run ()
{
   transfer (getScene ());
}

void testConnection ()
{
    TablePanel * a = new TablePanel;
    TablePanel * b = new TablePanel;
    a->data.title = "table a";
    transferData (a, b);
    put ("transfer data RESULT " + b->data.title);

    DataPanel * d = new DataPanel;
    TablePanel * c = new TablePanel;
    d->data.title = "data panel";
    transferData (d, c);
    put ("transfer data RESULT " + c->data.title);

    /*
    // QObject::connect (a, SIGNAL (produceData (DataCollection)), b, SLOT (receiveData (DataCollection))); // NO QUOTES
    QObject::connect (a, &TablePanel::produceData, b, &TablePanel::receiveData);
    a->data.title = "next table";
    a->broadcastData ();
    put ("broadcast data RESULT " + b->data.title);
    */

    TextPanel * e = new TextPanel;
    TextPanel * f = new TextPanel;
    // QObject::connect (e, SIGNAL (produceTitle (QString)), f, SLOT (receiveTitle (QString))); // NO QUOTES
    QObject::connect (e, &TextPanel::titleChanged, f, &TextPanel::receiveTitle);
    e->setTitle ("some text");
    e->broadcastTitle ();
    put ("broadcast title RESULT " + f->title ());
}
#endif

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
