
/* qt_code.cc */

#ifdef USE_CMM
   #include "cmm_decl.h"
#endif
#include "code-utils.h"

#include "edit.h"

#include "textio.h"
#include "dictionary.h"

#ifdef USE_CMM
   #include "cmm_data.hpp"
   #include "cmm_lexer.hpp"
   #include "cmm_product.hpp"
#endif

#include <QTextCursor>
#include <QHash>

#include <iostream>

OPEN_NAMESPACE

WindowIfc * global_window = nullptr;

// bool dbg = false;

/* --------------------------------------------------------------------- */

// string indexToFileName (int index) { return recallFileName (index); }
// int fileNameToIndex (string fileName) { return storeFileName (fileName); }

/* --------------------------------------------------------------------- */

template <class Data>
class Table
{
private:
    QHash <QString, int> name_dict;
    QList <Data> value_list;

public:
    void clear ()
    {
        name_dict.clear ();
        value_list.clear ();
    }

    int nameToIndex (string name)
    {
       /*
       int inx = 0;
       if (name_dict.contains (name))
       {
          inx = name_dict.get (name);
       }
       return inx;
       */
       // return name_dict.get (name);
       return name_dict.value (QString::fromStdString (name));
    }

    /*
    bool containsName (string name)
    {
       return name_dict.contains (name);
    }
    */

    int store (string name, Data value)
    {
       QString text = QString::fromStdString (name);
       int inx = 0;
       if (name_dict.contains (text))
       {
          // inx = name_dict.get (name);
          inx = name_dict.value (text);
       }
       else
       {
          inx = value_list.size () + 1;
          value_list.push_back (value);
          // name_dict.store (name, inx);
          name_dict.insert (text, inx);
       }
       return inx;
    }

    Data recall (int inx)
    {
        if (inx >= 1 && inx <= value_list.size ())
           return value_list [inx-1];
        else
           return Data ();
    }
};

/* --------------------------------------------------------------------- */

Table <QColor> color_table;
Table <QIcon> icon_table;

QColor indexToColor (int index)  { return color_table.recall (index); }
QIcon indexToIcon (int index) { return icon_table.recall (index); }

int colorNameToIndex (string name)
{
   int inx = color_table.nameToIndex (name);
   if (inx == 0)
      inx = color_table.store (name, QColor (name.c_str ()));
   return inx;
}

int iconNameToIndex (string name)
{
   int inx = icon_table.nameToIndex (name);
   #if QT_VERSION >= 0x040600
   if (inx == 0)
      inx = icon_table.store (name, QIcon::fromTheme (name.c_str ()));
   #endif
   return inx;
}

/* --------------------------------------------------------------------- */

QColor findColor (string name)
{
   int inx = colorNameToIndex (name);
   return indexToColor (inx);
}

QIcon findIcon (string name)
{
   int inx = iconNameToIndex (name);
   return indexToIcon (inx);
}

/* --------------------------------------------------------------------- */

void defineColor (string name, QColor color)
{
   color_table.store (name, color);
}

// void defineIcon (string name, QIcon icon)
void defineIcon (string name, string icon_name)
{
   #if QT_VERSION >= 0x040600
   icon_table.store (name, QIcon::fromTheme (icon_name.c_str ()));
   #endif
}

/* --------------------------------------------------------------------- */

typedef QList <int> IndexList;
typedef QStringList NameList;

class ColorTable
{
public:
    int inx;
    IndexList list;

    ColorTable () : inx (0) { }

    int nextColorIndex ()
    {
        int cnt = list.count ();
        if (inx >= cnt) inx = 0;
        int result = list [inx];
        inx ++;
        return result;
    }
};

typedef QHash <QString, ColorTable * > ColorTables;
ColorTables colorTables;

void addColorTable (string name, NameList list)
{
   QString text = QString::fromStdString (name);
   ColorTable * table = new ColorTable;
   int cnt = list.count ();
   for (int i = 0; i < cnt; i++)
       table->list.append (colorNameToIndex (list [i].toStdString ()));
   colorTables [text] = table;
}

void initColorTables ()
{
    addColorTable ("namespaceColors", NameList () << "olive");
    addColorTable ("classColors", NameList () << "blue" << "orange" << "gold");
    addColorTable ("enumColors", NameList () << "orange" );
    addColorTable ("typedefColors", NameList () << "cyan");

    addColorTable ("variableColors", NameList () << "#b15928" << "#ff7f00" << "#b2df8a" << "#a6cee3" <<"#1f78b4"<< "#6a3d9a" << "#cab2d6");
    addColorTable ("functionColors", NameList () << "#c65c8a" << "#70a845" << "#a361c7" << "#b68f40" << "#6587cd" << "#cc5a43" << "#4aac8d");

    addColorTable ("typeColors", NameList () << "#995729" <<
         "#D847D0" << "#B56AC5" << "#E96F0C" << "#DC7161" <<
         "#4D7279" << "#01AAF1" << "#D2A237" << "#C83E93" <<
         "#5D7DF7" << "#EFBB51" << "#108BBB" << "#5C84B8" << "#02F8BC" <<
         "#A5A9F7" << "#F28E64" << "#A461E6" << "#6372D3");
}

void cleanColorTables ()
{
   for (ColorTables::iterator iter = colorTables.begin (); iter != colorTables.end (); iter ++)
       delete *iter;
}

/* --------------------------------------------------------------------- */

Dictionary <int, Edit *> editor_cache;
QTextCursor cursor;
int cursor_file_inx;

/* --------------------------------------------------------------------- */

void refreshCursor (int file_inx)
{
    Edit * edit = nullptr;
    if (editor_cache.contains (file_inx))
    {
       edit = editor_cache.get (file_inx);
    }
    else
    {
       string file_name = recallFileName (file_inx);
       // cout << "OPEN EDITOR " << file_name << endl;
       if (global_window != nullptr)
          edit = global_window->openEditor (QString::fromStdString (file_name));
       {
          // win->resetEditorStyle (edit) // reset colors and properties, keep extra selection (bookmarks)
          editor_cache.store (file_inx, edit);
          // cout << "EDITOR " << file_name << endl;
          // edit.textCursor ().beginEditBlock ()
       }
    }

    if (edit != nullptr)
    {
       cursor = edit->textCursor ();
       cursor_file_inx = file_inx;
    }
    else
    {
       cursor = QTextCursor ();
       cursor_file_inx = 0;
    }
}

bool findPosition (int file_inx, int line, int col)
{
    bool pos_found = false;
    if (file_inx != 0)
    {
       if (file_inx != cursor_file_inx)
          refreshCursor (file_inx);
       if (file_inx == cursor_file_inx)
       {
           if (line > 0)
           {
              cursor.movePosition (QTextCursor::Start);
              cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::MoveAnchor, line-1);

              if (col > 0)
              {
                 cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::MoveAnchor, col-1);
              }
              pos_found = true;
           }
       }
    }
    return pos_found;
}

#if USE_CMM

bool selectToken (CmmLexer * lexer, bool prev = false)
{
    bool pos_found = false;

    /*
    if (prev)
       cout << "SELECT TOKEN PREV " << lexer->getPrevFileInx () << " " << lexer->getPrevLine () << " " <<  lexer->getPrevCol () << endl;
    else
       cout << "SELECT TOKEN " << lexer->getTokenFileInx () << " " << lexer->getTokenLine () << " " <<  lexer->getTokenCol () << endl;
    */

    if (prev)
       pos_found = findPosition (lexer->getPrevFileInx (), lexer->getPrevLine (), lexer->getPrevCol ());
    else
       pos_found = findPosition (lexer->getTokenFileInx (), lexer->getTokenLine (), lexer->getTokenCol ());

    if (pos_found)
    {
        /*
        int cnt = lexer->getTokenPos () - lexer->getPos ();
        cnt = 1;
        cursor.movePosition (QTextCursor::Right, QTextCursor::KeepAnchor, cnt);
        */
        // cursor.movePosition (QTextCursor::NextWord, QTextCursor::KeepAnchor);
        cursor.movePosition (QTextCursor::Right, QTextCursor::KeepAnchor);
    }
    return pos_found;
}

/* --------------------------------------------------------------------- */

void input_select_color (CmmDecl * decl, string color_table)
{
    QString text = QString::fromStdString (color_table);
    ColorTable * table = colorTables [text];
    if (table != nullptr)
    {
        decl->item_ink = table->nextColorIndex ();
        // cout << "COLOR TABLE " << color_table << " ... " << decl->item_ink << endl;
    }
}

void input_mark_defn (CmmDecl * decl)
{
    bool pos_found = findPosition (decl->src_file, decl->src_line, decl->src_col);
    if (pos_found)
    {
        cursor.movePosition (QTextCursor::NextWord, QTextCursor::KeepAnchor);

        QTextCharFormat fmt = cursor.charFormat ();
        fmt.setForeground (findColor("orange"));

        QString info = "";

        info = QString::fromStdString (decl->item_qual);
        if (decl->item_ink != 0)
           fmt.setForeground (indexToColor (decl->item_ink));

        fmt.setProperty (infoProperty, info); // even empty info property => no highlighting
        if (info != "")
            fmt.setProperty (defnProperty, info); // even empty info property => no highlighting

        cursor.setCharFormat (fmt);
    }
}

void input_mark_usage (CmmBasic * item, CmmDecl * decl)
{
    bool pos_found = findPosition (item->src_file, item->src_line, item->src_col);
    if (pos_found)
    {
        cursor.movePosition (QTextCursor::NextWord, QTextCursor::KeepAnchor);

        QTextCharFormat fmt = cursor.charFormat ();
        // fmt.setForeground (findColor ("lime"));

        QString info = "";
        if (decl != nullptr)
        {
           info = QString::fromStdString (decl->item_qual);
           if (decl->item_ink != 0)
              fmt.setForeground (indexToColor (decl->item_ink));
        }

        fmt.setProperty (infoProperty, info); // even empty info property => no highlighting

        cursor.setCharFormat (fmt);
    }
}

void input_mark_owner (CmmDecl * decl)
{
    bool pos_found = findPosition (decl->src_file, decl->src_line, decl->src_col);
    if (pos_found)
    {
        // cursor.movePosition (QTextCursor::NextWord, QTextCursor::KeepAnchor);
        QTextCharFormat fmt = cursor.charFormat ();
        fmt.setProperty (ownerProperty, QString::fromStdString (decl->item_qual));
        cursor.setCharFormat (fmt);
    }
}

void input_mark_outline (CmmDecl * decl)
{
    bool pos_found = findPosition (decl->src_file, decl->src_line, decl->src_col);
    if (pos_found)
    {
        // cursor.movePosition (QTextCursor::NextWord, QTextCursor::KeepAnchor);
        QTextCharFormat fmt = cursor.charFormat ();
        fmt.setProperty (outlineProperty, QString::fromStdString (decl->item_qual));
        cursor.setCharFormat (fmt);
    }
}

void input_mark_tooltip (CmmDecl * decl, string text)
{
    #if QT_VERSION >= 0x040300
    bool pos_found = findPosition (decl->src_file, decl->src_line, decl->src_col);
    if (pos_found)
    {
        QTextCharFormat fmt = cursor.charFormat ();
        if (fmt.hasProperty (QTextFormat::TextToolTip))
        fmt.setProperty (QTextFormat::TextToolTip, QString::fromStdString (text));
        cursor.setCharFormat (fmt);
    }
    #endif
}

void input_open_completion (CmmLexer * lexer, CmmDecl * decl, bool outside)
{
    bool pos_found = selectToken (lexer, /* prev = */ ! outside);
    if (pos_found)
    {
        QTextCharFormat fmt = cursor.charFormat ();
        // fmt.setForeground (QColor ("red"));
        fmt.setProperty (openProperty, QString::fromStdString (decl->item_qual));
        // fmt.setProperty (infoProperty, QString::fromStdString (decl->item_qual));
        cursor.setCharFormat (fmt);
    }
}

void input_close_completion (CmmLexer * lexer, CmmDecl * decl, bool outside)
{
    bool pos_found = selectToken (lexer, /* prev = */ outside);
    if (pos_found)
    {
        QTextCharFormat fmt = cursor.charFormat ();
        // fmt.setForeground (QColor ("red"));
        fmt.setProperty (closeProperty, QString::fromStdString (decl->item_qual));
        // fmt.setProperty (infoProperty, QString::fromStdString (decl->item_qual));
        cursor.setCharFormat (fmt);
    }
}

/* --------------------------------------------------------------------- */

struct UsageInfo
{
    int line;
    int col;
    CmmDecl * decl;
};


QList <UsageInfo> usage_list;

bool outputPosition (TextOutput * io)
{
    bool pos_found = false;
    int file_inx = io->fileInx;
    if (file_inx != 0)
    {
       if (file_inx != cursor_file_inx)
          refreshCursor (file_inx);
       if (file_inx == cursor_file_inx)
       {
          string text = io->incString ();
          cursor.movePosition (QTextCursor::End);
          cursor.insertText (QString::fromStdString (text));
          cursor.movePosition (QTextCursor::End);
          pos_found = true;
       }
    }
    return pos_found;
}

void output_init (TextOutput * io)
{
    usage_list.clear ();

    // clear output file
    bool pos_found = outputPosition (io);
    if (pos_found)
    {
        // cout << "NEW TEXT" << endl;
        cursor.movePosition (QTextCursor::Start);
        cursor.movePosition (QTextCursor::End, QTextCursor::KeepAnchor);
        cursor.insertText (""); // delete text
    }
}

void output_finish (TextOutput * io)
{
    // send remaining text to editor
    bool pos_found = outputPosition (io);

    if (pos_found)
    {
       int cnt = usage_list.size ();
       for (int inx = 0; inx < cnt; inx ++)
       {
          const UsageInfo & item = usage_list [inx];

          cursor.movePosition (QTextCursor::Start);
          cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::MoveAnchor, item.line-1);
          cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::MoveAnchor, item.col);

           cursor.movePosition (QTextCursor::PreviousWord, QTextCursor::KeepAnchor);

           QTextCharFormat fmt = cursor.charFormat ();
           // fmt.setForeground (findColor ("lime"));

           QString info = QString::fromStdString (item.decl->item_qual);
           fmt.setProperty (infoProperty, info); // even empty info property => no highlighting

           if (item.decl->item_ink != 0)
              fmt.setForeground (indexToColor (item.decl->item_ink));

           cursor.setCharFormat (fmt);
       }
    }
    usage_list.clear ();
}

void output_mark_usage (TextOutput * io, CmmDecl * decl)
{
    UsageInfo item;
    item.line = io->linePos;
    item.col = io->colPos;
    item.decl = decl;
    usage_list.append (item);
    #if 0
    // cout << "MARK USAGE " << io->fileInx << " " << io->linePos << " " << decl->item_qual << endl;
    bool pos_found = outputPosition (io);
    if (pos_found)
    {
        cursor.movePosition (QTextCursor::PreviousWord, QTextCursor::KeepAnchor);
        // cursor.movePosition (QTextCursor::StartOfLine);
        // cursor.movePosition (QTextCursor::EndOfLine, QTextCursor::KeepAnchor);

        QTextCharFormat fmt = cursor.charFormat ();

        QString info = "";
        if (decl != nullptr)
        {
           info = QString::fromStdString (decl->item_qual);
           if (decl->item_ink != 0)
              fmt.setForeground (indexToColor (decl->item_ink));

           // fmt.setToolTip (info);
        }

        fmt.setProperty (infoProperty, info); // even empty info property => no highlighting

        cursor.setCharFormat (fmt);
    }
    #endif
}

#endif // USE_CMM

/* --------------------------------------------------------------------- */

CLOSE_NAMESPACE

/* kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all */
