/* grep.h */

#ifndef GREP_H
#define GREP_H

#include <QTreeWidget>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>

#include <QProcess>

#include "ifc.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

class GrepView: public QWidget
{
   Q_OBJECT

   public:
      GrepView (WindowIfc * p_win);

      void prevItem ();
      void nextItem ();
      void grep (QString params);

   public slots:
      void onStopButton ();
      void onStartProcess ();
      void onStopProcess ();
      void onDataReady ();

   private:
      WindowIfc * win;

      QProcess * process;

      QTreeWidget * tree;
      QPushButton * stopButton;

      QString lastFileName;
      TreeItem * branch;

      bool startLine;
      bool middle;
      QString fileName;
      int lineNum;
      QString text;

      void initVariables ();
      void initLineVariables ();

      void showItem ();
};

/* ---------------------------------------------------------------------- */

class GrepDialog: public QDialog
{
   Q_OBJECT

   public:
      GrepDialog (GrepView * p_view);

   public slots :
      void search ();

   private:
      GrepView * grep_view;

      QLineEdit * pattern;
      QCheckBox * caseSensitive;
      QCheckBox * wholeWords;
      QCheckBox * regularExpression;
      QComboBox * directory;
};

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all

#endif // FILES_H
