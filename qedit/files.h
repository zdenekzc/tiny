/* files.h */

#ifndef FILES_H
#define FILES_H

#include <QTreeView>

class QMenu;

#include "ifc.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

class FileView : public QTreeView
{
   Q_OBJECT

   public:
      FileView (QWidget * win);
      void showPath (QString path);

   public slots:
      void onActivated (const QModelIndex & index);
      void onContextMenu (const QPoint & pos);
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all

#endif // FILES_H
