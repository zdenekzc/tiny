
/* edit.cc */

#include "edit.h"

#include <QKeyEvent>
#include <QAbstractItemView>
#include <QSyntaxHighlighter>
#include <QMenu>
#include <QScrollBar>
#include <QToolTip>
#include <QLineEdit>

#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>

// #if QT_VERSION < 0x060000
   #include <QRegExp> // Qt6 requires Qt6Core5Compat
// #endif

#include <iostream>
using namespace std;

#include "ifc.h"
#include "code-utils.h" // recallFileIndex

#ifdef USE_CMM
   #include "cmm_lexer.hpp"   // keywords of the grammar (cmm.g) for highlighting
#endif
// #include "tree.h"

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

inline QColor lighter (QColor color, int factor)
{
   #if QT_VERSION >= 0x040300
      return color.lighter (factor);
   #else
      return color;
   #endif
}

const QColor bookmark_colors [bookmark_color_count] =
             { lighter (QColor (Qt::yellow), 160),
               lighter (QColor (Qt::green), 160),
               lighter (QColor (Qt::blue), 160),
               lighter (QColor (Qt::red), 160),
               lighter (QColor (Qt::gray), 140) };

QColor Bookmark::getColor()
{
   return bookmark_colors [mark-1];
}

/* ---------------------------------------------------------------------- */

#if 0

struct HighlightingRule
{
   QRegExp pattern;
   QTextCharFormat format;
};

class Highlighter : public QSyntaxHighlighter
{
   // Q_OBJECT

   public:
      Highlighter (QTextDocument *parent = 0);

   protected:
      void highlightBlock (const QString & text) override;

   private:
      QVector<HighlightingRule> highlightingRules;

      QRegExp commentStartExpression;
      QRegExp commentEndExpression;

      QTextCharFormat keywordFormat;
      QTextCharFormat classFormat;
      QTextCharFormat singleLineCommentFormat;
      QTextCharFormat multiLineCommentFormat;
      QTextCharFormat quotationFormat;
      QTextCharFormat functionFormat;
};

Highlighter::Highlighter (QTextDocument *parent)
      : QSyntaxHighlighter (parent)
{
   {
      HighlightingRule rule;
      classFormat.setFontWeight (QFont::Bold);
      classFormat.setForeground (QColor ("darkorange"));
      rule.pattern = QRegExp ("\\b[A-Za-z]+\\b");
      rule.format = classFormat;
      highlightingRules.append (rule);
   }

   keywordFormat.setForeground (Qt::blue);
   keywordFormat.setFontWeight (QFont::Bold);

   QStringList keywordPatterns;
   keywordPatterns << "char" << "class" << "const"
   << "double" << "enum" << "explicit"
   << "friend" << "inline" << "int"
   << "long" << "namespace" << "operator"
   << "private" << "protected" << "public"
   << "short" << "signals" << "signed"
   << "slots" << "static" << "struct"
   << "template" << "typedef" << "typename"
   << "union" << "unsigned" << "virtual"
   << "void" << "volatile"
   << "function" << "for" << "float"
   << "string";

   foreach (const QString &pattern, keywordPatterns)
   {
      HighlightingRule rule;
      rule.pattern = QRegExp ("\\b" + pattern + "\\b");
      rule.format = keywordFormat;
      highlightingRules.append (rule);
   }

   {
      quotationFormat.setForeground (Qt::darkGreen);
      HighlightingRule rule;
      rule.pattern = QRegExp ("\".*\"");
      rule.format = quotationFormat;
      highlightingRules.append (rule);
   }

   {
      functionFormat.setFontItalic (true);
      functionFormat.setForeground (QColor ("coral"));
      HighlightingRule rule;
      rule.pattern = QRegExp ("\\b[A-Za-z0-9_]+[ ]*(?=\\()");
      rule.format = functionFormat;
      highlightingRules.append (rule);
   }

   {
      singleLineCommentFormat.setForeground (Qt::red);
      HighlightingRule rule;
      rule.pattern = QRegExp ("//[^\n]*");
      rule.format = singleLineCommentFormat;
      highlightingRules.append (rule);
   }

   multiLineCommentFormat.setForeground (Qt::red);

   {
      quotationFormat.setForeground (Qt::darkGreen);
      HighlightingRule rule;
      rule.pattern = QRegExp ("\".*\"");
      rule.format = quotationFormat;
      highlightingRules.append (rule);
   }

   {
      functionFormat.setFontItalic (true);
      functionFormat.setForeground (QColor ("coral"));
      HighlightingRule rule;
      rule.pattern = QRegExp ("\\b[A-Za-z0-9_]+(?=\\()");
      rule.format = functionFormat;
      highlightingRules.append (rule);
   }

   commentStartExpression = QRegExp ("/\\*");
   commentEndExpression = QRegExp ("\\*/");
}

void Highlighter::highlightBlock (const QString &text)
{
   foreach (const HighlightingRule &rule, highlightingRules)
   {
      QRegExp expression (rule.pattern);
      int index = expression.indexIn (text);
      while (index >= 0)
      {
         int length = expression.matchedLength ();
         setFormat (index, length, rule.format);
         index = expression.indexIn (text, index + length);
      }
   }
   setCurrentBlockState (0);

   int startIndex = 0;
   if (previousBlockState () != 1)
      startIndex = commentStartExpression.indexIn (text);

   while (startIndex >= 0)
   {
      int endIndex = commentEndExpression.indexIn (text, startIndex);
      int commentLength;
      if (endIndex == -1)
      {
         setCurrentBlockState (1);
         commentLength = text.length () - startIndex;
      }
      else
      {
         commentLength = endIndex - startIndex
                         + commentEndExpression.matchedLength ();
      }
      setFormat (startIndex, commentLength, multiLineCommentFormat);
      startIndex = commentStartExpression.indexIn (text, startIndex + commentLength);
   }
}

#else

/* ---------------------------------------------------------------------- */

class Highlighter : public QSyntaxHighlighter
{
   // Q_OBJECT

   public:
      Highlighter (QTextDocument * parent = 0);

   protected:
      void highlightBlock (const QString & text) override;

   private:
      bool enabled;

      QTextCharFormat keywordFormat;
      QTextCharFormat identifierFormat;
      QTextCharFormat qidentifierFormat;
      QTextCharFormat numberFormat;
      QTextCharFormat realFormat;
      QTextCharFormat characterFormat;
      QTextCharFormat stringFormat;
      QTextCharFormat separatorFormat;
      QTextCharFormat commentFormat;
      QSet <QString> keywords;   // from the generated lexer (one list with the grammar)

   public:
      bool isEnabled () { return enabled; }
      void setEnabled (bool value) { enabled = value; }
};

Highlighter::Highlighter (QTextDocument *parent) :
   QSyntaxHighlighter (parent),
   enabled (true)
{
   keywordFormat.setForeground (QColor ("darkRed"));
   identifierFormat.setForeground (QColor ("darkRed"));
   qidentifierFormat.setForeground (QColor ("darkgreen"));
   numberFormat.setForeground (QColor ("blue"));
   realFormat.setForeground (QColor ("magenta"));
   characterFormat.setForeground (QColor ("cornflowerblue"));
   stringFormat.setForeground (QColor ("blue"));
   separatorFormat.setForeground (QColor ("orange"));
   commentFormat.setForeground (QColor ("gray"));

   keywordFormat.setForeground (QColor ("darkBlue"));
   keywordFormat.setFontWeight (QFont::Bold);
   #ifdef USE_CMM
      // keywords = symbols of the generated lexer (cmm_lexer.cpp, from cmm.g) made of letters,
      // so the editor and the grammar share one list (docs/editor-support.md 6.1, 2026-12-10)
      CmmLexer lexer;
      for (int i = CmmLexer::STRING_LITERAL + 1; i <= CmmLexer::KEYWORD_throw; i ++)   // 0-5: names of token kinds
      {
         string s = lexer.conv (i);
         bool word = s.length () > 0;
         for (size_t k = 0; k < s.length () && word; k ++)
            word = (s [k] >= 'a' && s [k] <= 'z') || s [k] == '_';
         if (word) keywords.insert (QString::fromStdString (s));
      }
   #endif
}

inline bool isLetter (QChar c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

inline bool isDigit (QChar c)
{
    return c >= '0' && c <= '9';
}

inline bool isLetterOrDigit (QChar c)
{
    return isLetter (c) || isDigit (c);
}

void Highlighter::highlightBlock (const QString & text)
{
    if (!enabled)
       return;

    bool use_cursor = true; // enable_info_property;
    #if QT_VERSION < 0x040400
       use_cursor = false;
    #endif
    QTextCursor cursor;
    int cursor_inx = 0;
    if (use_cursor)
    {
        #if QT_VERSION >= 0x040400
           cursor = QTextCursor (currentBlock ());
        #endif
        cursor_inx = 0;
    }

    int cnt = text.length ();
    int inx = 0;
    bool inside_comment = previousBlockState () == 1;
    int start_comment = 0;

    while (inx < cnt)
    {
        if (inside_comment)
        {
            if (inx == 0)
                inx = 1;
            while (inx < cnt && (text[inx - 1] != '*' || text[inx] != '/')) inx++;
            if (inx < cnt)
            {
                inx = inx + 1;
                setFormat (start_comment, inx - start_comment, commentFormat);
                inside_comment = false;
            }
        }
        else
        {
            while (inx < cnt && text[inx] <= ' ') inx ++;
            int start = inx;
            if (inx < cnt)
            {
                QChar c = text [inx];
                QTextCharFormat fmt;
                if (use_cursor)
                {
                    cursor.movePosition (QTextCursor::NextCharacter, QTextCursor::MoveAnchor, inx + 1 - cursor_inx);
                    cursor_inx = inx + 1;
                    fmt = cursor.charFormat ();
                }
                if (isLetter (c))
                {
                    while (inx < cnt && isLetterOrDigit (text[inx])) inx ++;
                    if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else if (keywords.contains (text.mid (start, inx - start)))
                       setFormat (start, inx - start, keywordFormat);
                    else if (c == 'Q')
                       setFormat (start, inx - start, qidentifierFormat);
                    else
                       setFormat (start, inx - start, identifierFormat);
                }
                else if (isDigit (c))
                {
                    while (inx < cnt && isDigit (text[inx]))
                        inx = inx + 1;
                    if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else
                        setFormat (start, inx - start, numberFormat);
                }
                else if (c == '"')
                {
                    inx = inx + 1;
                    while (inx < cnt && text[inx] != '"') inx ++;
                    inx = inx + 1;
                    if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else
                        setFormat (start, inx - start, stringFormat);
                }
                else if (c == '\'')
                {
                    inx = inx + 1;
                    while (inx < cnt && text[inx] != '\'')
                        inx = inx + 1;
                    inx = inx + 1;
                    if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else
                        setFormat (start, inx - start, characterFormat);
                }
                else if (c == '/')
                {
                    inx = inx + 1;
                    if (inx < cnt && text[inx] == '/')
                    {
                        inx = cnt;
                        setFormat (start, inx - start, commentFormat);
                    }
                    else if (inx < cnt && text[inx] == '*')
                    {
                        inx = inx + 1;
                        inside_comment = true;
                        start_comment = inx - 2;
                    }
                    else if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else
                        setFormat (start, inx - start, separatorFormat);
                }
                else
                {
                    inx = inx + 1;
                    if (use_cursor && fmt.hasProperty (infoProperty))
                        { } // nothing
                    else
                        setFormat (start, inx - start, separatorFormat);
                }
            }
        }
    }

    if (inside_comment)
    {
        setFormat (start_comment, inx - start_comment, commentFormat);
        setCurrentBlockState (1);
    }
    else
    {
        setCurrentBlockState (0);
    }
}

#endif

/* ---------------------------------------------------------------------- */

void Edit::setCompleter (QCompleter * c)
{
   if (completer)
      QObject::disconnect (completer, 0, this, 0);

   completer = c;

   if (!completer)
      return;

   completer->setWidget (this);
   completer->setCompletionMode (QCompleter::PopupCompletion);
   completer->setCaseSensitivity (Qt::CaseInsensitive);

   QObject::connect (completer, SIGNAL (activated (const QString&)),
                     this, SLOT (insertCompletion (const QString&)));
}

void Edit::insertCompletion (const QString & completion)
{
   if (completer->widget () != this)
      return;
   QTextCursor tc = textCursor ();
   int extra = completion.length () - completer->completionPrefix ().length ();
   tc.movePosition (QTextCursor::Left);
   tc.movePosition (QTextCursor::EndOfWord);
   tc.insertText (completion.right (extra));
   setTextCursor (tc);
}

QString Edit::textUnderCursor () const
{
   QTextCursor tc = textCursor ();
   tc.select (QTextCursor::WordUnderCursor);
   return tc.selectedText ();
}

void Edit::focusInEvent (QFocusEvent *e)
{
   if (completer)
      completer->setWidget (this);
   QTextEdit::focusInEvent (e);
}

void Edit::keyPressEvent (QKeyEvent *e)
{
   if (bookmarkKeyPressEvent (e))
      return;

   if (completer && completer->popup ()->isVisible ())
   {
      // The following keys are forwarded by the completer to the widget
      switch (e->key ())
      {
         case Qt::Key_Enter:
         case Qt::Key_Return:
         case Qt::Key_Escape:
         case Qt::Key_Tab:
         case Qt::Key_Backtab:
            e->ignore ();
            return; // let the completer do default behavior
         default:
            break;
      }
   }

   bool isShortcut = ( (e->modifiers () & Qt::ControlModifier) && e->key () == Qt::Key_Space); // Ctrl+Space
   if (!completer || !isShortcut) // dont process the shortcut when we have a completer
      QTextEdit::keyPressEvent (e);

   const bool ctrlOrShift = e->modifiers () & (Qt::ControlModifier | Qt::ShiftModifier);
   if (!completer || (ctrlOrShift && e->text ().isEmpty ()))
      return;

   static QString eow ("~!@#$%^&*()_+{}|:\"<>?,./;'[]\\-="); // end of word
   bool hasModifier = (e->modifiers () != Qt::NoModifier) && !ctrlOrShift;
   QString completionPrefix = textUnderCursor ();

   QString text = e->text ();
   if (!isShortcut)
      if (hasModifier || text.isEmpty () || completionPrefix.length () < 3 || eow.contains (text.right (1)))
      {
         completer->popup ()->hide ();
         return;
      }

   if (completionPrefix != completer->completionPrefix ())
   {
      completer->setCompletionPrefix (completionPrefix);
      completer->popup ()->setCurrentIndex (completer->completionModel ()->index (0, 0));
   }
   QRect cr = cursorRect ();
   cr.setWidth (completer->popup ()->sizeHintForColumn (0)
                + completer->popup ()->verticalScrollBar ()->sizeHint ().width ());
   completer->complete (cr); // popup it up!
}

/* ---------------------------------------------------------------------- */

Edit::Edit (WindowIfc * p_win) :
   QTextEdit (p_win),
   completer (NULL),
   win (p_win)
{
   setLineWrapMode (QTextEdit::NoWrap); // otherwise line numbers are different

   setMouseTracking (true);

   Highlighter * highlighter = new Highlighter (document ());

   QStringList wordList;
   // wordList << "alpha" << "beta" << "gamma";
   wordList = getCompletionList ();

   QCompleter * completer = new QCompleter (wordList, this);
   completer->setModelSorting (QCompleter::CaseInsensitivelySortedModel);
   completer->setCaseSensitivity (Qt::CaseInsensitive);
   #if QT_VERSION >= 0x040300
       completer->setWrapAround (false);
   #endif
   this->setCompleter (completer);

   #if 0
   append ("// comment");
   append ("/* comment */");
   append ("");
   append ("namespace M { }");
   append ("");
   append ("int n = 1;");
   append ("double v = 2.2;");
   append ("string s = \"abc\";");
   append ("string t = \'abc\';");
   append ("float f = sin (0);");
   append ("");
   append ("class Hello");
   append ("{");
   append ("   private:");
   append ("      int x, y, z;");
   append ("   public:");
   append ("      void fce ();");
   append ("};");
   #endif

   init ();
   init2 ();
}

/* ---------------------------------------------------------------------- */

void Edit::select (int line, int column, int endLine, int endColumn)
{
   if (line > 0)
   {
       QTextCursor cursor = this->textCursor ();

       cursor.movePosition (QTextCursor::Start);
       cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::MoveAnchor, line-1);

       if (column > 0)
       {
          cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::MoveAnchor, column-1);
       }

       if (endLine >= line) // select text area
       {
          cursor.movePosition (QTextCursor::QTextCursor::Down, QTextCursor::KeepAnchor, endLine-line);

          if (endColumn > 0)
          {
             if (endLine == line)
             {
                cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::KeepAnchor, endColumn-column);
             }
             else if (endLine > line)
             {
                cursor.movePosition (QTextCursor::QTextCursor::StartOfLine, QTextCursor::KeepAnchor);
                cursor.movePosition (QTextCursor::QTextCursor::Right, QTextCursor::KeepAnchor, endColumn);
             }
          }
          else
          {
              // no endColumn, select to the end of line
              cursor.movePosition (QTextCursor::QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
          }
       }

       this->setTextCursor (cursor);
       this->ensureCursorVisible ();
   }
}

/* ---------------------------------------------------------------------- */

QString Edit::getCommentMark ()
{
    QString mark = "";
    QString fileName = getFileName ();
    if (fileName.endsWith (".py") || fileName.endsWith (".sh"))
       mark = "#";
    else
       mark = "//";
    return mark;
}

void Edit::editorFunction (EditFunc func)
{
    int delta = 1; // indent, unindent

    QString mark;
    if (func == commentFunc)
       mark = getCommentMark () + " ";
    if (func == uncommentFunc)
       mark = getCommentMark () + " ";

    bool has_selection;
    int current_line, stop_line;

    QTextCursor cursor = textCursor ();
    cursor.beginEditBlock ();

    if (cursor.hasSelection ())
    {
        has_selection = true;

        int start = cursor.selectionStart ();
        int stop = cursor.selectionEnd ();

        cursor.setPosition (stop);
        stop_line = cursor.blockNumber ();
        if (cursor.atBlockStart ())
           stop_line --;

        cursor.setPosition (start);
        current_line = cursor.blockNumber ();

        // NO setTextCursor (cursor);
    }
    else
    {
         has_selection = false;
         // current_line = current_cursor.blockNumber ();
         // stop_line = current_line;
    }
    cursor.movePosition (QTextCursor::StartOfLine);
    // cout << endl;
    // cout << "Begin selection " << start_line << "," << stop_line << endl;


    bool cont = true;
    while (cont)
    {
        switch (func)
        {
             case indentFunc:
                  {
                      for (int i = 1; i <= delta; i++)
                         cursor.insertText (" ");
                  }
                  break;

             case unindentFunc:
                  {
                      QString line = cursor.block ().text ();
                      // printText (line);

                      if (line.startsWith ('\t'))
                      {
                          cursor.deleteChar ();
                          for (int i = 1; i < delta; i++)
                              cursor.insertText (" ");
                      }
                      else
                      {
                          bool stop = false;
                          int len = line.length ();
                          for (int i = 0; i < delta && i < len && ! stop; i++)
                          {
                              if (line [i] == ' ')
                              {
                                 cursor.deleteChar ();
                              }
                              else
                              {
                                 stop = true;
                              }
                          }
                      }
                  }
                  break;

              case commentFunc:
                   {
                       cursor.insertText (mark);
                   }
                   break;

              case uncommentFunc:
                   {
                      QString line = cursor.block ().text ();
                      int inx = 0;
                      int cnt = line.length ();
                      while (inx < cnt && line[inx] <= ' ')
                      {
                          cursor.movePosition (QTextCursor::NextCharacter);
                          inx = inx + 1;
                      }
                      int m = mark.length ();
                      if (inx + m <= cnt && line.mid (inx, m) == mark)
                      {
                          for (int i = 0; i < m; i++)
                              cursor.deleteChar ();
                          inx = inx + m;
                          if (inx < cnt && line[inx] == ' ')
                              cursor.deleteChar ();
                      }
                  }
                  break;
          }

          cont = false;
          if (has_selection)
          {
             if (current_line < stop_line)
             {
                cont = true;
                cursor.movePosition (QTextCursor::NextBlock);
                // cout << "Current line " << current_line << endl;
                // cout << "Block number " << current_cursor.blockNumber () << endl;
                // cout << "Block text " << current_cursor.block ().text ().toStdString () << endl;

                current_line ++;
             }
          }
    }

    cursor.endEditBlock ();
}

/* ---------------------------------------------------------------------- */

void Edit::comment ()
{
    editorFunction (commentFunc);
}

void Edit::uncomment ()
{
    editorFunction (uncommentFunc);
}

void Edit::indent ()
{
    editorFunction (indentFunc);
}

void Edit::unindent ()
{
    editorFunction (unindentFunc);
}

/* ---------------------------------------------------------------------- */

/*
void printText (QString s)
{
    cout << "Text " ;
    int len = s.length ();
    for (int inx = 0; inx < len ; inx++)
    {

       QChar c = s [inx];
       int code = c.toLatin1 ();
       if (code >= 32 && code < 127)
          cout << "'" << (char) code << "'";
       else
          cout << c.unicode();
       cout << " ";
    }
    cout << endl;
}
*/

/* ---------------------------------------------------------------------- */

bool Edit::bookmarkKeyPressEvent (QKeyEvent * e)
{
    bool done = false;
    Qt::KeyboardModifiers modifiers = e->modifiers ();
    // cout << "BOOKMARK EVENT " << std::hex << modifiers << " " << (int (modifiers) & int (Qt::KeypadModifier)) << endl;
    if ((modifiers & Qt::KeypadModifier) == 0)
    {
        Qt::KeyboardModifiers mask = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
        Qt::KeyboardModifiers mod = modifiers & mask;
        int key = e->key ();
        // cout << "BOOKMARK KEY " << key << endl;
        if (mod == Qt::ControlModifier && key >= Qt::Key_1 && key <= Qt::Key_5)
        {
            // cout << "GO TO BOOKMARK " << key << endl;
            gotoBookmark (key - Qt::Key_0);
            done = true;
        }
        else if (mod == Qt::MetaModifier && key >= Qt::Key_1 && key <= Qt::Key_5)
        {
            // cout << "SET BOOKMARK " << key << endl;
            setBookmark (key - Qt::Key_0);
            done = true;
        }
        else if (mod == (Qt::ControlModifier | Qt::ShiftModifier))
        {
            // cout << "SET BOOKMARK " << key << endl;
            if (key == Qt::Key_Exclam)
            {
                setBookmark (1);
                done = true;
            }
            if (key == Qt::Key_At)
            {
                setBookmark (2);
                done = true;
            }
            if (key == Qt::Key_NumberSign)
            {
                setBookmark (3);
                done = true;
            }
            if (key == Qt::Key_Dollar)
            {
                setBookmark (4);
                done = true;
            }
            if (key == Qt::Key_Percent)
            {
                setBookmark (5);
                done = true;
            }
        }
    }
    return done;
}

void Edit::setBookmark (int markType)
{
    if (markType < 1) markType = 1;
    if (markType > bookmark_color_count) markType = bookmark_color_count;

    int line = textCursor ().blockNumber ();
    QList <ExtraSelection> selections = extraSelections ();
    bool found = false;
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt && ! found; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty) &&
            item.format.intProperty (bookmarkProperty) == markType &&
            item.cursor.blockNumber () == line)
            {
               selections.removeAt (inx);
               setExtraSelections (selections);
               found = true;
            }
    }
    if (!found)
    {
        QColor lineColor = bookmark_colors [markType - 1];
        ExtraSelection item = QTextEdit::ExtraSelection ();
        item.format.setBackground (lineColor);
        item.format.setProperty (bookmarkProperty, markType);
        item.format.setProperty (QTextFormat::FullWidthSelection, QVariant (true));
        item.cursor = textCursor ();
        selections.append (item);
        setExtraSelections (selections);
    }
    if (win != NULL)
        win->refreshBookmarks ();
}

void Edit::gotoBookmark (int markType)
{
    if (markType < 1) markType = 1;
    if (markType > bookmark_color_count) markType = bookmark_color_count;

    int line = textCursor ().blockNumber ();
    QList <ExtraSelection> selections = extraSelections ();
    bool found = false;
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt && ! found; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty) &&
            item.format.intProperty (bookmarkProperty) == markType &&
            item.cursor.blockNumber () > line)
            {
                setTextCursor (item.cursor);
                found = true;
            }
    }
    for (int inx = 0; inx < cnt && ! found; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty) &&
            item.format.intProperty (bookmarkProperty) == markType)
        {
            setTextCursor (item.cursor);
            found = true;
        }
    }
}

void Edit::gotoPrevBookmark (int markType)
{
    int line = textCursor ().blockNumber ();
    QList <ExtraSelection> selections = extraSelections ();
    bool found = false;
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt && ! found; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty) &&
            item.cursor.blockNumber () < line)
            setTextCursor (item.cursor);
    }
}

void Edit::gotoNextBookmark (int markType)
{
    int line = textCursor ().blockNumber ();
    QList <ExtraSelection> selections  = extraSelections ();
    bool found = false;
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt && ! found; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty) &&
            item.cursor.blockNumber () > line)
        {
            setTextCursor (item.cursor);
            found = true;
        }
    }
}

void Edit::clearBookmarks ()
{
    // clear all bookmarks in one document
    QList <ExtraSelection> selections = extraSelections ();
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty))
        {
            selections.removeAt (inx);
            cnt --;
        }
        else
        {
           inx ++;
        }
    }
    setExtraSelections (selections);
    // if (win != NULL)
    //    win.bookmarks.activate ();
}

BookmarkList Edit::getBookmarks ()
{
    BookmarkList result;
    QList <ExtraSelection> selections = extraSelections ();
    int cnt = selections.count ();
    for (int inx = 0; inx < cnt; inx++)
    {
        ExtraSelection item = selections [inx];
        if (item.format.hasProperty (bookmarkProperty))
        {
            QTextCursor cursor = item.cursor;
            Bookmark answer;
            answer.line = cursor.blockNumber () + 1;
            answer.column = cursor.columnNumber () + 1;
            answer.mark = item.format.intProperty (bookmarkProperty);
            result.append (answer);
        }
    }
    return result;
}

void Edit::setBookmarks (BookmarkList bookmarks)
{
    QList <QTextEdit::ExtraSelection> selections = extraSelections ();
    int max = sizeof (bookmark_colors) / sizeof (bookmark_colors [0]);
    int cnt = bookmarks.count ();
    for (int inx = 0; inx <= cnt; inx ++)
    {
        Bookmark bookmark =  bookmarks [inx];
        QTextEdit::ExtraSelection item;
        item.cursor = textCursor ();
        item.cursor.movePosition (QTextCursor::Start);
        if (bookmark.line > 0)
            item.cursor.movePosition (QTextCursor::NextBlock, QTextCursor::MoveAnchor, bookmark.line - 1);
        int index = bookmark.mark;
        if (index < 1)
            index = 1;
        if (index > max)
            index = max;
        item.format.setBackground (bookmark_colors [index - 1]);
        item.format.setProperty (bookmarkProperty, index);
        item.format.setProperty (QTextFormat::FullWidthSelection, QVariant (true));
        selections.append (item);
    }
    setExtraSelections (selections);
}

/* ---------------------------------------------------------------------- */

void Edit::init ()
{
    // setLineWrapMode (QPlainTextEdit::NoWrap);
    setMouseTracking (true);
    // highlighter = Highlighter (document ());
    // lastCursor = NULL;
    lastUnderline = 0;
    // lastUnderlineColor = 0;
}

void Edit::showStatus (QString text)
{
    // if (win != NULL)
    //     win.showStatus (text);
}

void Edit::onCursorPositionChanged ()
{
    QTextCursor cursor = textCursor ();
    int line = cursor.blockNumber () + 1;
    int column = cursor.columnNumber () + 1;
    showStatus ("Line: " + QString::number (line) + " Col: " + QString::number (column));
}

void Edit::selectLine (int line)
{
    QTextCursor cursor = textCursor ();
    cursor.movePosition (QTextCursor::Start);
    cursor.movePosition (QTextCursor::NextBlock, QTextCursor::MoveAnchor, line - 1);
    cursor.movePosition (QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
    setTextCursor (cursor);
    ensureCursorVisible ();
}

void Edit::selectLineByPosition (int pos)
{
    QTextCursor cursor = textCursor ();
    cursor.setPosition (pos);
    cursor.movePosition (QTextCursor::StartOfLine);
    cursor.movePosition (QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
    setTextCursor (cursor);
    ensureCursorVisible ();
}

/*
void Edit::select2 (int start_line, int start_col, int stop_line, int stop_col)
{
    QTextCursor cursor = textCursor ();
    cursor.movePosition (QTextCursor::Start);
    cursor.movePosition (QTextCursor::NextBlock, QTextCursor::MoveAnchor, start_line - 1);
    cursor.movePosition (QTextCursor::NextCharacter, QTextCursor::MoveAnchor, start_col - 1);
    if (start_line == stop_line)
    {
        cursor.movePosition (QTextCursor::NextCharacter, QTextCursor::KeepAnchor, stop_col - start_col + 1);
    }
    else
    {
        cursor.movePosition (QTextCursor::NextBlock, QTextCursor::KeepAnchor, stop_line - start_line);
        cursor.movePosition (QTextCursor::StartOfLine, QTextCursor::KeepAnchor);
        cursor.movePosition (QTextCursor::NextCharacter, QTextCursor::KeepAnchor, stop_col);
    }
    setTextCursor (cursor);
}
*/

/* ---------------------------------------------------------------------- */

bool Edit::event (QEvent * e)
{
    QEvent::Type type = e->type ();
    // show tooltip for current word
    if (type == QEvent::ToolTip)
    {
        // QToolTipEvent * te = e;
        QString tooltip = "";
        QHelpEvent * h = dynamic_cast <QHelpEvent *> (e);
        QTextCursor cursor = cursorForPosition (h->pos ());
        cursor.select (QTextCursor::WordUnderCursor);
        if (cursor.selectedText () != "")
        {
            QTextCharFormat fmt = cursor.charFormat ();
            #if QT_VERSION >= 0x040300
            if (fmt.hasProperty (QTextFormat::TextToolTip))
                tooltip = fmt.toolTip ();
            #endif
            if (tooltip == "")
                if (fmt.hasProperty (defnProperty))
                    tooltip = fmt.stringProperty (defnProperty);
            if (tooltip == "")
                if (fmt.hasProperty (infoProperty))
                    tooltip = fmt.stringProperty (infoProperty);
        }
        if (tooltip != "")
            QToolTip::showText (h->globalPos (), tooltip);
        else
            QToolTip::hideText ();
        return true;
    }
    else
        return QTextEdit::event (e);
}

void Edit::mouseMoveEvent (QMouseEvent * e)
{
    // hide previous cursor underline
    if (! lastCursor.isNull ())
    {
        QTextCharFormat fmt = lastCursor.charFormat ();
        fmt.setFontUnderline (lastUnderline);
        fmt.setUnderlineColor (lastUnderlineColor);
        lastCursor.setCharFormat (fmt);
        lastCursor = QTextCursor ();
    }

    Qt::KeyboardModifiers mask = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    Qt::KeyboardModifiers mod = e->modifiers () & mask;

    // Ctrl Mouse Move : underline word under cursor
    if (mod == Qt::ControlModifier)
    {
        QTextCursor cursor = cursorForPosition (e->pos ());
        if (cursor.selectedText () == "")
            cursor.select (QTextCursor::WordUnderCursor);
        QTextCharFormat fmt = cursor.charFormat ();
        if (fmt.hasProperty (defnProperty))
        {
            lastCursor = cursor;
            lastUnderline = fmt.fontUnderline ();
            lastUnderlineColor = fmt.underlineColor ();
            fmt.setFontUnderline (true);
            fmt.setUnderlineColor (Qt::red);
            cursor.setCharFormat (fmt);
        }
        else if (fmt.hasProperty (infoProperty))
        {
            lastCursor = cursor;
            lastUnderline = fmt.fontUnderline ();
            lastUnderlineColor = fmt.underlineColor ();
            fmt.setFontUnderline (true);
            fmt.setUnderlineColor (Qt::blue);
            cursor.setCharFormat (fmt);
        }
    }
    QTextEdit::mouseMoveEvent (e);
}

void Edit::mousePressEvent (QMouseEvent * e)
{
    Qt::KeyboardModifiers mask = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    Qt::KeyboardModifiers mod = e->modifiers () & mask;

    QString object_name = "";
    QTextCursor cursor = cursorForPosition (e->pos ());
    cursor.select (QTextCursor::WordUnderCursor);
    QTextCharFormat fmt = cursor.charFormat ();
    if (fmt.hasProperty (infoProperty))
    {
       object_name = fmt.stringProperty (infoProperty);
    }

    // Ctrl Mouse : jump
    if (mod == Qt::ControlModifier)
    {
       if (object_name != "")
          win->jumpToObject (object_name);
    }

    // Ctrl Shift Mouse : show properties
    if (mod == Qt::ControlModifier)
    {
       if (object_name != "")
          win->showObjectProperties (object_name);
    }

    // Ctrl Win Mouse : find compiler data
    if (mod == (Qt::ControlModifier | Qt::MetaModifier))
    {
        QTextCursor cursor = cursorForPosition (e->pos ());
        int fileInx = getFileIndex ();
        int line = cursor.blockNumber () + 1;
        int column = cursor.columnNumber () + 1;
        win->treeLookup (fileInx, line, column);
    }

    //  Win Mouse : open KDevelop, ...
    if (mod == Qt::MetaModifier)
    {
        QTextCursor cursor = cursorForPosition (e->pos ());
        QString fileName = getFileName ();
        int line = cursor.blockNumber () + 1;
        int column = cursor.columnNumber () + 1;
        win->openIDE (fileName, line, column);
    }

    QTextEdit::mousePressEvent (e);
}

/* ---------------------------------------------------------------------- */

void Edit::displayProperty (QMenu * menu, QTextCharFormat format, QString title, int property)
{
    if (format.hasProperty (property))
        menu->addAction (title + ": " + format.stringProperty (property));
}

void Edit::contextMenuEvent (QContextMenuEvent * e)
{
    #if QT_VERSION >= 0x040400
       QMenu * menu = createStandardContextMenu (e->pos ());
    #else
       QMenu * menu = createStandardContextMenu ();
    #endif
    QTextCursor cursor = cursorForPosition (e->pos ());
    cursor.select (QTextCursor::WordUnderCursor);
    #if QT_VERSION >= 0x050000
    {
        menu->addSeparator ();
        QTextCharFormat fmt = cursor.charFormat ();
        if (fmt.hasProperty (infoProperty))
        {
            QString name = fmt.stringProperty (infoProperty);

            QAction * act = menu->addAction ("Show Memo");
            connect (act, &QAction::triggered, [=] { win->showMemo (name); });

            act = menu->addAction ("Show References");
            connect (act, &QAction::triggered, [=] { win->showReferences (name); });

            if (name != "")
            {
                act = menu->addAction ("Show Properties");
                connect (act, &QAction::triggered, [=] { win->showObjectProperties (name); });

                act = menu->addAction ("Jump to Object");
                connect (act, &QAction::triggered, [=] { win->jumpToObject (name); });
            }
        }
    }
    #endif
    menu->addSeparator ();
    cursor = textCursor ();
    QString text = "line: " + QString::number (cursor.blockNumber () + 1);
    text = text + ", column: " + QString::number (cursor.columnNumber () + 1);
    menu->addAction (text);
    menu->addAction ("selected text: " + cursor.selectedText ());
    menu->addAction ("context: " + findContext (cursor));
    QTextCharFormat fmt = cursor.charFormat ();
    #if QT_VERSION >= 0x040300
    displayProperty (menu, fmt, "tooltip", QTextFormat::TextToolTip);
    #endif
    displayProperty (menu, fmt, "info", infoProperty);
    displayProperty (menu, fmt, "defn", defnProperty);
    displayProperty (menu, fmt, "open", openProperty);
    displayProperty (menu, fmt, "close", closeProperty);
    displayProperty (menu, fmt, "outline", outlineProperty);
    menu->exec (e->globalPos ());
}

/* ---------------------------------------------------------------------- */


/*
void Edit::showObjectProperties (QString name)
{
    TreeItem * node = win->treeFindItem (name);
    if (node != nullptr)
    {
        win->showProperties (node);
    }
}

void Edit::jumpToObject (QString name)
{
    TreeItem * node = win->treeFindItem (name);
    if (node != nullptr)
    {
        win->showTreeItem (node);
        win->showEditor (node);
        win->showProperties (node);
    }
}
*/

#if 0
void * Edit::findIdentifier (QString qual_name)
{
    void * data = findGlobalData ();
    if (data != NULL)
    {
        #if 0
        name_list = qual_name->split ('.');
        for (name in name_list)
        {
            answer = NULL;
            if (hasattr (data, "item_dict"))
                answer = data.item_dict.get (name);
            if (answer == NULL && hasattr (data, "registered_scopes"))
                answer = data.registered_scopes.get (name);
            if (answer == NULL && isinstance (data, dict))
                answer = data.get (name);
            if (answer == NULL)
                return NULL;
            data = answer;
        }
        #endif
    }
    return data;
}
#endif

QString Edit::findContext (QTextCursor cursor)
{
    QString result = "";
    int level = 0;
    bool first = true;
    int position = cursor.position ();
    bool found = false;
    QTextBlock block = cursor.block ();
    while (! found && block.isValid ())
    {
        QTextBlock::iterator begin = block.begin ();
        QTextBlock::iterator iter = block.end ();
        bool stop = false;
        if (iter != begin)
            iter --;
        else
            stop = true;
        while (! stop && ! found)
        {
            QTextFragment fragment = iter.fragment ();
            bool ok = true;
            if (first)
                ok = fragment.position () < position;
            if (ok)
            {
                QTextCharFormat fmt = fragment.charFormat ();
                if (fmt.hasProperty (closeProperty))
                    level ++;
                if (fmt.hasProperty (openProperty))
                {
                    if (level == 0)
                    {
                        result = fmt.stringProperty (openProperty);
                        found = true;
                    }
                    level --;
                }
            }
            if (iter != begin)
                iter --;
            else
                stop = true;
        }
        block = block.previous ();
        first = false;
    }
    return result;
}

/* ---------------------------------------------------------------------- */

QStringList Edit::getCompletionList ()
{

    QStringList result;
#if 0
    result << "Completion" << "List";

    QTextCursor cursor = textCursor ();
    QString context = findContext (cursor);
    result.append ("CONTEXT " + context);

    CmmDecl * decl = nullptr;
    if (context == "")
        decl = win->getEditorScope ();
    else
        decl = win->getTree()->findDecl (context);

    CmmScope * scope = convScope (decl);
    // cout << "COMPLETION SCOPE " << scope << endl;
    while (scope != nullptr)
    {
        result.append ("SCOPE " + QString::fromStdString (scope->item_qual));
        for (CmmDecl * item : scope->item_list)
        {
            result.append (QString::fromStdString (item->item_name));
            // cout << "COMPLETION " << item->item_name << endl;
        }
        scope = scope->item_context;
    }
#endif
    return result;
}

/* ---------------------------------------------------------------------- */

QString Edit::getCursorInfo ()
{
    QString name = "";
    QTextCursor cursor = textCursor ();
    cursor.select (QTextCursor::WordUnderCursor);
    QTextCharFormat fmt = cursor.charFormat ();
    if (fmt.hasProperty (infoProperty))
        name = fmt.stringProperty (infoProperty);
    return name;
}

/* ---------------------------------------------------------------------- */

void Edit::gotoNextFunction ()
{
    bool found = false;
    QTextCursor cursor = textCursor ();
    QTextBlock block = cursor.block ().next ();
    while (!found && block.isValid ())
    {
        QTextBlock::iterator iter = block.begin ();
        while (!found && !iter.atEnd ())
        {
            QTextFragment fragment = iter.fragment ();
            if (fragment.isValid ())
            {
                QTextCharFormat fmt = fragment.charFormat ();
                if (fmt.hasProperty (outlineProperty))
                {
                    cursor.setPosition (block.position ());
                    setTextCursor (cursor);
                    found = true;
                }
            }
            iter ++;
        }
        block = block.next ();
    }
}

void Edit::gotoPrevFunction ()
{
    bool found = false;
    QTextCursor cursor = textCursor ();
    QTextBlock block = cursor.block ().previous ();
    while (!found && block.isValid ())
    {
        QTextBlock::iterator iter = block.end ();
        QTextBlock::iterator begin = block.begin ();
        while (!found && iter != begin)
        {
            QTextFragment fragment = iter.fragment ();
            if (fragment.isValid ())
            {
                QTextCharFormat fmt = fragment.charFormat ();
                if (fmt.hasProperty (outlineProperty))
                {
                    cursor.setPosition (block.position ());
                    setTextCursor (cursor);
                    found = true;
                }
            }
            iter --;
        }
        block = block.previous ();
    }
}

/* ---------------------------------------------------------------------- */

void Edit::gotoBegin ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderToMinimum);
}

void Edit::gotoEnd ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderToMaximum);
}

void Edit::gotoPageUp ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderPageStepSub);
}

void Edit::gotoPageDown ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderPageStepAdd);
}

void Edit::scrollUp ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepSub);
}

void Edit::scrollDown ()
{
    verticalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepAdd);
}

void Edit::scrollLeft ()
{
    horizontalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepSub);
}

void Edit::scrollRight ()
{
    horizontalScrollBar ()->triggerAction (QAbstractSlider::SliderSingleStepAdd);
}

/* ---------------------------------------------------------------------- */

void Edit::enlargeFont ()
{
    QFont font = document ()->defaultFont ();
    if (font.pixelSize () > 0)
        font.setPixelSize (font.pixelSize () + 1);
    else
        font.setPointSize (font.pointSize () + 1);
    document ()->setDefaultFont (font);
}

void Edit::shrinkFont ()
{
    QFont font = document ()->defaultFont ();
    if (font.pixelSize () > 0)
    {
        if (font.pixelSize () > 8)
            font.setPixelSize (font.pixelSize () - 1);
    }
    else if (font.pointSize () > 8)
    {
        font.setPointSize (font.pointSize () - 1);
    }
    document ()->setDefaultFont (font);
}

/* ---------------------------------------------------------------------- */

void Edit::moveLines (bool up)
{
    QTextCursor cursor = textCursor ();
    cursor.beginEditBlock ();

    int length = 0;
    if (!cursor.hasSelection ())
    {
        cursor.movePosition (QTextCursor::StartOfBlock);
        cursor.movePosition (QTextCursor::NextBlock, QTextCursor::KeepAnchor);
    }
    else
    {
        int start = cursor.selectionStart ();
        int stop = cursor.selectionEnd ();

        cursor.setPosition (start);
        cursor.movePosition (QTextCursor::StartOfBlock);

        cursor.setPosition (stop, QTextCursor::KeepAnchor);
        if (! cursor.atBlockStart ())
        {
             cursor.movePosition (QTextCursor::NextBlock, QTextCursor::KeepAnchor);
             if (! cursor.atBlockStart ())
             {
                cursor.movePosition (QTextCursor::End);
                cursor.insertBlock (); // to prevent some bug
                // cursor.insertBlock (); // to prevent some bug
                cursor.setPosition (start);
                cursor.movePosition (QTextCursor::StartOfBlock);
                cursor.setPosition (stop, QTextCursor::KeepAnchor);
                cursor.movePosition (QTextCursor::NextBlock, QTextCursor::KeepAnchor);
             }
        }

        length = cursor.selectionEnd () - cursor.selectionStart ();
    }

    setTextCursor (cursor);
    cut ();
    setTextCursor (cursor);
    cursor = textCursor ();
    if (up)
        cursor.movePosition (QTextCursor::PreviousBlock);
    else
        cursor.movePosition (QTextCursor::NextBlock);
    setTextCursor (cursor);
    paste ();

    if (length == 0)
       cursor.movePosition (QTextCursor::PreviousBlock);
    else
       cursor.setPosition (cursor.position () - length, QTextCursor::KeepAnchor);
    setTextCursor (cursor);
    cursor.endEditBlock ();
}

void Edit::moveLinesUp ()
{
    moveLines (true);
}

void Edit::moveLinesDown ()
{
    moveLines (false);
}

/* ---------------------------------------------------------------------- */

void Edit::init2 ()
{
    findBox = NULL;
    lineBox = NULL;
    origFileName = "";
    origTimeStamp = QDateTime ();
    origText = "";
    closeWithoutQuestion = false;
    // setEditFont (this);
}

void Edit::findText ()
{
    if (lineBox != NULL)
    {
        lineBox->hide ();
    }
    if (findBox != NULL)
    {
        findBox->edit = this;
        findBox->open ();
    }
}

void Edit::findNext ()
{
    if (findBox != NULL)
    {
        findBox->edit = this;
        findBox->findNext ();
    }
}

void Edit::findPrev ()
{
    if (findBox != NULL)
    {
        findBox->edit = this;
        findBox->findPrev ();
    }
}

void Edit::replaceText ()
{
    if (lineBox != NULL)
    {
        lineBox->hide ();
    }
    if (findBox != NULL)
    {
        findBox->edit = this;
        findBox->open ();
    }
}

void Edit::findSelected ()
{
    findText ();
    if (findBox != NULL)
        findBox->line->lineEdit ()->setText (textCursor ().selectedText ());
}

void Edit::findIncremental ()
{
    findText ();
    if (findBox)
    {
        findBox->line->lineEdit ()->setText (textCursor ().selectedText ());
        findBox->incremental = true;
    }
}

void Edit::goToLine ()
{
    if (findBox != NULL)
    {
        findBox->hide ();
    }
    if (lineBox != NULL)
    {
        lineBox->edit = this;
        lineBox->open ();
    }
}

QString Edit::getFileName ()
{
    return origFileName;
}

int Edit::getFileIndex ()
{
    return recallFileIndex (origFileName.toStdString ());
}

QString Edit::readFileData (QString  fileName)
{
    QString text = "";
    QFile f (fileName);
    if (f.open (QIODevice::ReadOnly))
    {
       QTextStream stream (&f);
       #if QT_VERSION < 0x060000
          stream.setCodec ("UTF-8");
       #else
          stream.setEncoding (QStringConverter::Utf8);
       #endif
       text = stream.readAll ();
       f.close ();
       if (stream.status() != QTextStream::Ok)
       {
          QMessageBox::warning (this, "Read File Error", "Error reading file : " + fileName);
       }
    }
    else
    {
        QMessageBox::warning (this, "Read File Error", "Cannot open file : " + fileName);
    }
    return text;
}

void Edit::readFile (QString fileName)
{
    QFileInfo fi (fileName);
    origFileName = fi.absoluteFilePath ();
    origTimeStamp = fi.lastModified ();
    origText = "";

    QFile f (origFileName);
    if (f.open (QIODevice::ReadOnly))
    {
       QTextStream stream (&f);
       #if QT_VERSION < 0x060000
          stream.setCodec ("UTF-8");
       #else
          stream.setEncoding (QStringConverter::Utf8);
       #endif
       QString text = stream.readAll ();
       f.close ();
       if (stream.status() == QTextStream::Ok)
       {
          // if (text.length () > 64 * 1024)
          //    highlighter.enabled = false;
          origText = text;
          setPlainText (text);
          // document ()->setModified (false);
       }
       else
       {
          QMessageBox::warning (this, "Read File Error", "Error reading file : " + fileName);
       }
    }
    else
    {
       QMessageBox::warning (this, "Read File Error", "Cannot open file : " + fileName);
    }
}

void Edit::writeFile (QString fileName)
{
    QString text = toPlainText ();

    QFileInfo fi (fileName);
    origFileName = fi.absoluteFilePath ();
    origTimeStamp = fi.lastModified ();
    origText = "";

    QFile f (fileName);
    if (f.open (QIODevice::WriteOnly))
    {
       QTextStream stream (&f);
       #if QT_VERSION < 0x060000
          stream.setCodec ("UTF-8");
       #else
          stream.setEncoding (QStringConverter::Utf8);
       #endif
       stream << text;
       f.close ();
       if (stream.status() == QTextStream::Ok)
       {
           #if QT_VERSION >= 0x050a00
              origTimeStamp = f.fileTime (QFile::FileModificationTime);
           #else
              QFileInfo fi2 (fileName);
              origTimeStamp = fi2.lastModified ();
           #endif
           origText = text;
           // document ()->setModified (false);
       }
       else
       {
          QMessageBox::warning (this, "Write File Error", "Error writing file : " + fileName);
       }
    }
    else
    {
        QMessageBox::warning (this, "Write File Error", "Cannot open file: " + fileName);
    }

}

bool Edit::isModified ()
{
    QString text = toPlainText ();
    return text != origText;
}

bool Edit::isModifiedOnDisk ()
{
    bool result = false;

    QFileInfo fi (origFileName);
    if (fi.lastModified() > origTimeStamp)
    {
        // time stamp changed
        QString text = "";
        QFile f (origFileName);
        if (f.open (QIODevice::ReadOnly))
        {
           QTextStream stream (&f);
           #if QT_VERSION < 0x060000
              stream.setCodec ("UTF-8");
           #else
              stream.setEncoding (QStringConverter::Utf8);
           #endif
           text = stream.readAll ();
           f.close ();
           if (stream.status() != QTextStream::Ok || text != toPlainText ())
           {
                // text changed
                result = true;
           }
        }
    }
    return result;
}

void Edit::openFile ()
{
    QString fileName = QFileDialog::getOpenFileName (this, "Open File");
    if (fileName != "")
        readFile (fileName);
}

void Edit::saveFile ()
{
    writeFile (origFileName);
}

void Edit::saveFileAs ()
{
    QString fileName = QFileDialog::getSaveFileName (this, "Save File As", origFileName);
    if (fileName != "")
        writeFile (fileName);
}

void Edit::reloadFile ()
{
    readFile (origFileName);
}

/* ---------------------------------------------------------------------- */

FindBox::FindBox (QWidget * parent) :
   QWidget (parent)
{
    edit = NULL;
    small = false;
    red = lighter (QColor (Qt::red), 160);
    green = lighter (QColor (Qt::green), 160);

    horiz_layout = new QHBoxLayout;
    setLayout (horiz_layout);

    closeButton = new QToolButton;
    #if QT_VERSION >= 0x040600
    closeButton->setIcon (QIcon::fromTheme ("dialog-close"));
    #endif
    closeButton->setShortcut (QKeySequence ("Esc"));
    connect (closeButton, SIGNAL (clicked ()), this, SLOT (hide ()));

    horiz_layout->addWidget (closeButton);
    label = new QLabel;
    label->setText ("Find:");
    horiz_layout->addWidget (label);

    line = new QComboBox;
    line->setEditable (true);
    horiz_layout->addWidget (line);

    clearButton = new QToolButton;
    #if QT_VERSION >= 0x040600
    clearButton->setIcon (QIcon::fromTheme ("edit-clear-list"));
    #endif
    connect (clearButton, SIGNAL (clicked ()), line, SLOT (clearEditText ()));
    horiz_layout->addWidget (clearButton);

    wholeWords = new QCheckBox;
    wholeWords->setText ("Whole &words");
    horiz_layout->addWidget (wholeWords);

    matchCase = new QCheckBox;
    matchCase->setText ("Match &case");
    horiz_layout->addWidget (matchCase);

    nextButton = new QPushButton;
    nextButton->setText ("&Next");
    connect (nextButton, SIGNAL (clicked ()), this, SLOT (findNext ()));
    horiz_layout->addWidget (nextButton);

    prevButton = new QPushButton;
    prevButton->setText ("&Prev");
    connect (prevButton, SIGNAL (clicked ()), this , SLOT (findPrev ()));
    horiz_layout->addWidget (prevButton);

    #if QT_VERSION >= 0x040500
       horiz_layout->setStretch (2, 10);
    #endif
    connect (line->lineEdit(), SIGNAL (returnPressed ()), this, SLOT (returnPressed ()));
    connect (line, SIGNAL (editTextChanged (QString)), this, SLOT (textChanged (QString)));

    setVisible (false);
}

void FindBox::resizeEvent (QResizeEvent * e)
{
    int w = e->size ().width ();
    if (w < 640)
    {
        if (! small)
        {
            wholeWords->setText ("&Words");
            matchCase->setText ("&Case");
            small = true;
        }
    }
    else if (small)
    {
        wholeWords->setText ("Whole &words");
        matchCase->setText ("Match &case");
        small = false;
    }
    QWidget::resizeEvent (e);
}

void FindBox::returnPressed ()
{
    findNext ();
}

void FindBox::textChanged (QString text)
{
    findNext ();
    #if QT_VERSION < 0x050f00
       QTextDocument::FindFlags opt (0);
    #else
       QTextDocument::FindFlags opt;
    #endif
    if (wholeWords->isChecked ())
        opt = opt | QTextDocument::FindWholeWords;
    if (matchCase->isChecked ())
        opt = opt | QTextDocument::FindCaseSensitively;
    QTextCursor cursor;
    int pos;
    if (incremental)
    {
        cursor = edit->textCursor ();
        cursor.setPosition (start);
        edit->setTextCursor (cursor);
    }
    else
    {
        cursor = edit->textCursor ();
        pos = cursor.position ();
    }
    bool ok = edit->find (text, opt);
    if (!ok)
        ok = edit->find (text, opt | QTextDocument::FindBackward);
    if (!incremental)
    {
        cursor.setPosition (pos);
        edit->setTextCursor (cursor);
    }
    QColor color;
    if (ok)
        color = green;
    else
        color = red;
    QWidget * widget = line->lineEdit ();
    QPalette palette = widget->palette ();
    QPalette::ColorRole role = widget->backgroundRole ();
    palette.setColor (role, color);
    widget->setPalette (palette);
}

void FindBox::open ()
{
    show ();
    line->setFocus ();
    line->lineEdit ()->selectAll ();
    incremental = false;
    start = 0;
    if (edit != NULL)
        start = edit->textCursor ().position ();
}

void FindBox::findNext ()
{
    findStep (false);
}

void FindBox::findPrev ()
{
    findStep (true);
}

void FindBox::findStep (bool back)
{
    QString text = line->currentText ();
    if (text != "")
    {
        if (line->findText (text) == -1)
            line->addItem (text);
        #if QT_VERSION < 0x050f00
           QTextDocument::FindFlags opt (0);
        #else
           QTextDocument::FindFlags opt;
        #endif
        if (wholeWords->isChecked ())
            opt = opt | QTextDocument::FindWholeWords;
        if (matchCase->isChecked ())
            opt = opt | QTextDocument::FindCaseSensitively;
        if (back)
            opt = opt | QTextDocument::FindBackward;
        bool ok = edit->find (text, opt);
        if (!ok)
        {
            if (back)
                edit->moveCursor (QTextCursor::End);
            else
                edit->moveCursor (QTextCursor::Start);
            edit->find (text, opt);
        }
    }
}

/* ---------------------------------------------------------------------- */

GoToLineBox::GoToLineBox (QWidget * parent) :
   QWidget (parent)
{
    edit = NULL;

    horiz_layout = new QHBoxLayout;
    setLayout (horiz_layout);

    closeButton = new QToolButton;
    #if QT_VERSION >= 0x040600
       closeButton->setIcon (QIcon::fromTheme ("dialog-close"));
    #endif
    closeButton->setShortcut (QKeySequence ("Esc"));
    connect (closeButton, SIGNAL (clicked ()), this, SLOT (hide ()));
    horiz_layout->addWidget (closeButton);

    label = new QLabel;
    label->setText ("Go to line:");
    horiz_layout->addWidget (label);

    line = new QSpinBox;
    horiz_layout->addWidget (line);

    button = new QPushButton;
    button->setText ("Go");
    horiz_layout->addWidget (button);

    horiz_layout->addStretch ();
    connect (line, SIGNAL (editingFinished ()), this, SLOT (editingFinished ()));

    setVisible (false);
}

void GoToLineBox::open ()
{
    QTextCursor cursor = edit->textCursor ();
    QTextDocument * document = edit->document ();
    line->setMinimum (1);
    line->setMaximum (document->blockCount ());
    line->setValue (cursor.blockNumber () + 1);
    line->setFocus ();
    line->selectAll ();
    show ();
}

void GoToLineBox::editingFinished ()
{
    edit->selectLine (line->value ());
}

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
