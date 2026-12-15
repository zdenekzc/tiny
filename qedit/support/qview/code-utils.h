
/* code-utils.h */

#ifndef CODE_UTILS_H
#define CODE_UTILS_H

/* ---------------------------------------------------------------------- */

#include <QColor>
#include <QIcon>

class QTextCursor;

#include "ifc.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

class CmmLexer;
class CmmBasic;
class CmmDecl;

class TextOutput;
// class Edit;

extern WindowIfc * global_window;

// extern bool dbg;

// string indexToFileName (int index);
// int fileNameToIndex (string fileName);
string recallFileName (int index);
int    recallFileIndex (string file_name);

QColor findColor (string name);
QIcon findIcon (string name);

void defineColor (string name, QColor color);
// void defineIcon (string name, QIcon icon);
void defineIcon (string name, string icon_name);

int colorNameToIndex (string name);
int iconNameToIndex (string name);

QColor indexToColor (int index);
QIcon indexToIcon (int index);

void initColorTables ();
void cleanColorTables ();

void input_select_color (CmmDecl * decl, string color_table);

void input_mark_usage (CmmBasic * item, CmmDecl * decl);
void input_mark_defn (CmmDecl * item);

void input_mark_owner (CmmDecl * decl);
void input_mark_outline (CmmDecl * decl);
void input_mark_tooltip (CmmDecl * decl, string note);

void input_open_completion (CmmLexer * lexer, CmmDecl * decl, bool outside = false);
void input_close_completion (CmmLexer * lexer, CmmDecl * decl, bool outside = false);

void output_init (TextOutput * io);
void output_finish (TextOutput * io);
void output_mark_usage (TextOutput * io, CmmDecl * decl);

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

#endif // CODE_UTILS_H
