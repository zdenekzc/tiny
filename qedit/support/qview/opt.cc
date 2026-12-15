
/* opt.cc */

#include "opt.h"

#include "inf.h"
#include "std.h"
#include "str.h"
#include "textio.h"
#include "envio.h"

#ifdef USE_CMM
   #include "comp.h"
#endif

#include <QFileInfo>

#include <fstream>  // ifstream (cecko: drive prisel neprimo)
#include <stdlib.h> // getenv
#include <stdio.h> // popen, getline

#include <iostream>
#include <sstream>
using namespace std;

OPEN_NAMESPACE

/* ---------------------------------------------------------------------- */

string list_to_string (string_list list)
{
    string txt = "";
    int cnt = list.size ();
    for (int inx = 0; inx < cnt; inx ++)
    {
        if (txt != "") txt += " ";
        txt += list [inx];
    }
    return txt;
}

string_list string_to_list (const string txt)
{
    // cout << "string_to_list " << txt << endl;
    string_list result;
    int inx = 0;
    int len = txt.length ();
    while (inx < len)
    {
        while (inx < len && txt [inx] <= ' ') inx ++;
        int start = inx;
        while (inx < len && txt [inx] > ' ') inx ++;
        if (inx > start)
        {
           result.push_back (txt.substr (start, inx-start));
           // cout << "item " << txt.substr (start, inx-start) << endl;
        }
    }
    return result;
}

/* ---------------------------------------------------------------------- */

QStringList qstring_list (string_list list)
{
    QStringList result;
    int cnt = list.size ();
    for (int inx = 0; inx < cnt; inx++)
        result.append (QString::fromStdString (list [inx]));
    return result;
}

void add_string_list (QStringList & target, string_list list)
{
    int cnt = list.size ();
    for (int inx = 0; inx < cnt; inx++)
    {
        string item = list [inx];
        // cout << "add " << item << endl;
        target.append (QString::fromStdString (item));
    }
}

/* ---------------------------------------------------------------------- */

string process_query (FILE * f)
// read output from external command
{
   string result = "";
   bool stop = false;

   while (! stop)
   {
      // read line
      char * buf = NULL;
      size_t size = 0;
      ssize_t len = getline (&buf, &size, f);
      if (len >= 0)
      {
         if (len > 0 && buf [len] == 0) len --;
         if (result != "")
            result += lf;
         result += string (buf, len);
         free (buf);
      }
      else
      {
         stop = true;
      }
   }

   return result;
}

string query (string command)
// call external command
{
   string result = "";

   #ifdef __linux__
      FILE * f = popen (command.c_str (), "r");
      if (f == NULL)
      {
         error ("Cannot execute: " + command);
      }
      else
      {
         result = process_query (f);
         pclose (f);
      }
   #else
      error ("Cannot execute: " + command);
   #endif

   // info (command + " -> " + result);
   return result;
}

/* ---------------------------------------------------------------------- */

// GCC / Clang options

string get_token (const string txt, int & inx, int len)
{
   int i = inx;
   while (i < len && txt [i] <= ' ' && txt [i] != lf) i++;
   int start = i;
   while (i < len && txt [i] > ' ' && txt [i] != lf) i++;
   inx = i;
   // info ("get_token " + QuoteStr (txt.substr (start, inx-start)));
   return txt.substr (start, inx-start);
}

string get_rem (const string txt, int & inx, int len)
{
   int i = inx;
   while (i < len && txt [i] <= ' ' && txt [i] != lf) i++;
   int start = i;
   while (i < len && txt [i] != lf) i++;
   int stop = i;

   if (txt[i] == lf)
      i ++;
   inx = i;

   // info ("get_rem " + QuoteStr (txt.substr (start, stop-start)));
   return txt.substr (start, stop-start);
}

string_list gcc_options (string gcc, bool defs)
{
   if (gcc == "")
      gcc = "gcc";

   string_list options;

   string cmd = "echo 'int main () { }' | " + gcc + " -v -x c++ -dD -E - 2>&1";
   string answer = query (cmd);

   // include directories

   {
      string txt = answer;

      string pattern = "#include <...> search starts here:";
      string::size_type start = txt.find (pattern);
      if (start != string::npos)
         start = start + pattern.length ();

      string::size_type stop = txt.find ("End of search list");

      if (start != string::npos && stop != string::npos)
      {
         txt = txt.substr (start, stop-start);

         int len = txt.length ();
         int inx = 0;

         while (inx < len)
         {
            string dir = get_rem (txt, inx, len);
            if (dir != "")
            {
               options.push_back ("-I" + dir);
            }
         }
      }
   }

   // conditional symbols

   if (defs)
   {
      string txt = answer;
      int len = txt.length ();
      int inx = 0;

      while (inx < len)
      {
         string key = get_token (txt, inx, len);
         if (key == "#define")
         {
             string name = get_token (txt, inx, len);
             string value = get_rem (txt, inx, len);

             // ignore internal macros
             // if (name.rfind("__", 0) != 0)
             {
                if (value == "")
                   options.push_back ("-D" + name);
                else
                   options.push_back ("-D" + name + "=" + value);
             }
          }
         else
         {
            get_rem (txt, inx, len);
         }
      }
   }

   return options;
}

/* ---------------------------------------------------------------------- */

string_list gcc_lib_dirs (string gcc)
{
   if (gcc == "")
      gcc = "gcc";

   string_list dirs;

   string cmd = gcc + " -print-search-dirs";
   string answer = query (cmd);
   // cout << "LIB DIR (1) " << answer << endl;

   string mark = "libraries: =";
   string::size_type inx = answer.find (mark);
   if (inx != string::npos)
   {
      inx = inx + mark.length ();
      answer = answer.substr (inx);
      // cout << "LIB DIR (2) " << answer << endl;
      string::size_type pos = answer.find ("\n", inx);
      if (pos != string::npos)
      {
          answer = answer.substr (0, pos-inx);
          // cout << "LIB DIR (3) " << answer << endl;
      }

      string::size_type len = answer.length ();
      inx = 0;
      while (inx < len)
      {
         // cout << "LIB DIR (4) " << answer.substr (inx) << endl;
         pos = answer.find (":", inx);
         if (pos != string::npos)
         {
            dirs.push_back (answer.substr (inx, pos-inx));
            inx = pos + 1;
         }
         else
         {
            inx = len;
         }
      }
   }

   // for (string s : dirs)
   //     cout << "LIB DIR " << s << endl;

   return dirs;
}

/* ---------------------------------------------------------------------- */

// pkg-config / llvm-congig options

string_list cmd_options (string cmd)
{
   string txt = query (cmd);
   int len = txt.length ();

   string_list list;
   int inx = 0;
   while (inx < len)
   {
      while (inx < len && txt [inx] <= ' ') inx ++;
      int start = inx;
      while (inx < len && txt [inx] > ' ') inx ++;
      if (start < inx)
      list.push_back (txt.substr (start, inx-start));
   }

   return list;
}

string_list pkg_options (string pkg, string options, string pkg_config_path)
{
   string cmd = "pkg-config " + pkg + " " + options;
   if (pkg_config_path != "")
   {
      string env = getenv ("PKG_CONFIG_PATH");
      if (env != "") pkg_config_path = pkg_config_path + ":" + env;
      cmd = "PKG_CONFIG_PATH=" + pkg_config_path + " " + cmd;
   }
   return cmd_options (cmd);
}

string_list pkg_cflags (string pkg, string pkg_config_path)
{
   return pkg_options (pkg, "--cflags", pkg_config_path);
}

string_list pkg_libs (string pkg, string pkg_config_path)
{
   return pkg_options (pkg, "--libs", pkg_config_path);
}

/* ---------------------------------------------------------------------- */

string read_file (string file_name)
{
    string result = "";
    ifstream f (file_name.c_str ());

    if (f.is_open())
    {
        stringstream buffer;
        buffer << f.rdbuf();
        result = buffer.str();
        f.close ();
    }
    // cout << "read_file " << file_name << " : " << result << endl;
    return result;
}

int get_number (string txt)
{
   int result = 0;
   int len = txt.length ();
   int i = 0;
   while (i < len && ((txt[i] < '0' || txt [i] > '9'))) i ++;
   while (i < len && (txt[i] >= '0' && txt [i] <= '9'))
   {
       result = 10 * result + txt[i] - '0';
       i ++;
   }
   return result;
}

/* ---------------------------------------------------------------------- */

string_list common_cflags ()
{
   string_list list;

   int fedora = get_number (read_file ("/etc/fedora-release"));
   int debian = get_number (read_file ("/etc/debian_version"));
   bool archlinux = file_exists ("/etc/arch-release");
   cout << "Fedora " << fedora << endl;
   cout << "Debian " << debian << endl;
   cout << "ArchLinux " << archlinux << endl;

   if (fedora == 34)
   {
       list = gcc_options ("clang -std=c++11", true);
       // qt example
   }

   else if (fedora == 38)
   {
       list = gcc_options ("clang", true);
       // qt example
   }

   else if (fedora == 42)
   {
       list = gcc_options ("gcc-14", false); // Fedora 42
       // dnf install gcc14-c++
       // qt example
   }

   else if (fedora == 43 || fedora == 44)
   {
       list = gcc_options ("clang++ -stdlib=libc++", true); // Fedora 43, 44
       list.push_back ("-std=c++20");
       list.push_back ("-fexceptions");
       list.push_back ("-w");
       // dnf install libcxx libcxx-devel
       // qt example
   }
   else if (fedora == 45)
   {
       list = gcc_options ("clang++ -stdlib=libc++", true); // Fedora 43, 44
       list.push_back ("-std=c++20");
       list.push_back ("-fexceptions");
       list.push_back ("-w");
       // libraries.push_back ("/usr/lib64/libc++.so.1.0");
       // dnf install libcxx libcxx-devel
       // qt example
   }

   else if (archlinux)
   {
       list = gcc_options ("clang++ -stdlib=libc++", true);
       list.push_back ("-w");

       // pacman -S libc++
       // qt example
       // cout requires libraries.push_back ("/usr/lib/libc++.so.1.0");
       // compileAndRun_new : O.K.

       /*
       list = gcc_options ("gcc", true);
       list.push_back ("-w");
       list.push_back ("-std=gnu++23");
       // list.push_back ("-Wno-error=system-headers");
       // list.push_back ("-U__BFLT16_DIG__");
       // list.push_back ("-D__STDC_WANT_IEC_60559_TYPES_EXT__");
       // list.push_back ("-fgnu-runtime");

       list.push_back ("-U__BFLT16_DIG__ ");
       list.push_back ("-D_Float32=float");
       list.push_back ("-D_Float64=double");
       list.push_back ("-D_Float32x=double");
       list.push_back ("-D_Float64x=__float128");
       */

   }


   else if (debian == 9) // STRETCH
   {
       list = gcc_options ("gcc", false); // NO defines
       list.push_back ("-std=c++11");
       list.push_back ("-fPIC");
       // list.push_back ("-D STRETCH");
       // qt example
   }

   else if (debian == 10) // BUSTER
   {
       list = gcc_options ("gcc", false); // NO defines
       list.push_back ("-std=c++11");
       list.push_back ("-fPIC");
       // list.push_back ("-D STRETCH");
       // qt example
   }

   else if (debian == 11) // BULLSEYE
   {
       list = gcc_options ("gcc", false);
       list.push_back ("-fPIC");
       // qt example
   }

   else if (debian == 12) // BOOKWORM
   {
       list = gcc_options ("clang", true);
       // no qt example
   }

   else if (debian == 13)// TRIXIE
   {
       list = gcc_options ("clang", true);
       // qt example
   }

   else
   {
      // string_list list = gcc_options ("gcc", true);
      // string_list list = gcc_options ("clang", true);
   }


   // clang -print-resource-dir
   // clang -print-search-dirs
   // clang -print-file-name=include
   // -Wl,--allow-shlib-undefined

   #if 1
      #if 1
         list.push_back ("-I.");
         list.push_back ("-I../utils");
         list.push_back ("-I../gram");
         list.push_back ("-I../utils");
         list.push_back ("-I../cmm");
      #endif
      // list.push_back ("-Iinput");
      #ifdef USE_QT4
         add_list (list, pkg_cflags (pkg_qt4));
      #elif defined (USE_QT5)
         add_list (list, pkg_cflags (pkg_qt5));
      #elif defined (USE_QT6)
         add_list (list, pkg_cflags (pkg_qt6));
      #endif
      // list.push_back ("-frtti");
      // list.push_back ("-fexceptions");
      // list.push_back ("-w");
      // list.push_back ("-fexceptions");
   #endif
   return list;
}

string_list common_libs ()
{
   string_list list;
   #if 1
      list.push_back ("-lstdc++");
   #endif
   #if 1
      list.push_back ("-L../utils");
      list.push_back ("-Wl,-rpath");
      list.push_back ("-Wl,../utils");
      list.push_back ("-lutils");
   #endif
   #ifdef USE_QT4
      add_list (list, pkg_libs (pkg_qt4));
   #elif defined (USE_QT5)
      add_list (list, pkg_libs (pkg_qt5));
   #elif defined (USE_QT6)
      add_list (list, pkg_libs (pkg_qt6));
   #endif
   return list;
}

/* ---------------------------------------------------------------------- */

string get_exec (const string txt, int & inx, int len)
// call external command `command` or $(command)
{
   // cout << "get_exec " << txt.substr (inx) << endl;
   string result = "";
   int i = inx;
   // cout << "inx " << inx << endl;
   // cout << "len " << len << endl;
   // cout << "character " << txt[inx] << endl;
   // cout << "equal " << (txt[inx] == '`') << endl;
   // cout << "quote " << ((inx < len) && (txt[inx] == '`')) << endl;

   // while (i < len && txt [i] <= ' ') i++;

   if (i < len && txt [i] == '`')
   {
       // cout << "point 1" << endl;
       int start = i;
       i++;
       while (i < len && txt [i] != '`') i++;
       if (i < len && txt [i] == '`')
       {
          result = txt.substr (start+1, i-start-1);
          inx = i;
          // cout << "quoted: " << result << endl;
       }
   }
   else if (i < len && txt [i] == '$')
   {
       int start = i;
       i++;
       if (i < len && txt [i] == '(')
       {
          // cout << "point 1 " << i << endl;
          i++;
          int level = 0;
          while (i < len && txt [i] != ')' && level == 0) i++;
          {
             if (txt [i] == '(') level ++;
             if (txt [i] == ')') level ++;
             i ++;
          }
          // cout << "point 2 " << i << endl;
          if (i < len)
          {
             // cout << "point 3 " << i << endl;
             result = txt.substr (start+2, i-start-3);
             inx = i;
             // cout << "bash: " << result << endl;
          }
       }
   }
   return result;
}

/* ---------------------------------------------------------------------- */

void get_opt_and_val (string & opt, string & val,
                      const string txt, int & inx, int len)
// get option name and option value from string
{
   opt = "";
   val = "";

   bool found = false;
   int i = inx;

   // while (i < len && txt [i] <= ' ') i++;

   if (i < len && txt [i] == '-')
   {
       int start = i;
       i++;
       if (i < len && txt [i] == '-')
       {
          i++;
          while (i < len && (isLetterOrDigit (txt [i]) || txt[i] == '-')) i++;
          opt = txt.substr (start, i-start);
          found = true;
       }
       else
       {
          if (isLetterOrDigit (txt [i]))
          {
             i ++;
             opt = txt.substr (start, i-start);
             found = true;
          }
       }

       if (found)
       {
           // cout << "option " << opt << endl;
           // cout << "text " << txt.substr (i)  << endl;
           while (i < len && txt [i] <= ' ') i++;
           /*
           if (i < len && txt [i] == '"')
           {
              start = i;
              while (i < len && txt [i] != '"') i++; // !?
              val = txt.substr (start, i-start);
           }
           else
           */
           if (i < len && txt [i] != '-' && txt [i] != '`' && txt [i] != '$')
           {
              start = i;
              while (i < len && txt [i] > ' ') i++;
              val = txt.substr (start, i-start);
           }
       }
   }
   else
   {
      while (i < len && txt [i] > ' ') i++;
   }

   inx = i;
}

/* ---------------------------------------------------------------------- */

// add relevant options to lexer / parser

void get_lexer_options (EnvInput & lexer, const string txt)
{
   int inx = 0;
   int len = txt.length ();
   string opt;
   string val;
   while (inx < len)
   {
       get_opt_and_val (opt, val, txt, inx, len);
       // cout << "opt: " << opt << endl;
       // cout << "val: " << val << endl;

       if (opt == "-I")
          if (val != "")
          {
              cout << "include directory " << val << endl;
              lexer.incl_directories.addInclDir (val);
          }


       if (opt == "-D")
       {
           string name;
           string value;
           int i = val.find ('=');
           if (i != string::npos)
           {
               name = Left (val, i);
               value = Right (val, val.length () - i -1);
           }
           cout << "define symbol " << name << " " << value << endl;
           lexer.symbols.defineSymbol (name, value);
       }
   }
}

/* ---------------------------------------------------------------------- */

// filter linker options

string get_linker_options (const string txt)
{
   string options = "";

   int inx = 0;
   int len = txt.length ();
   string opt;
   string val;

   while (inx < len)
   {
       get_opt_and_val (opt, val, options, inx, len);

       if (opt == "-L")
          if (val != "")
          {
              if (options != "") options += " ";
              options += "-L" + val;
              cout << "add library directory " << val << endl;
          }

       if (opt == "-l")
          if (val != "")
          {
              if (options != "") options += " ";
              options += "-l" + val;
              cout << "add library -l" << val << endl;
          }

      if (opt == "--Wl")
      {
          if (options != "") options += " ";
          options += opt + val;
      }
   }

   return options;
}

/* ---------------------------------------------------------------------- */

void evaluate_options (string_list & options, const string txt)
{
   // cout << "evaluate_options input: " << txt << endl;
   int inx = 0;
   int len = txt.length ();
   string opt;
   string val;

   while (inx < len)
   {
       while (inx < len && txt [inx] <= ' ') inx ++;

       string exec = get_exec (txt, inx, len);
       if (exec != "")
       {
          cout << "query: " << exec << endl;
          string answer = query (exec);
          add_list (options, string_to_list (answer));
       }
       else
       {
           get_opt_and_val (opt, val, txt, inx, len);
           if (opt != "")
           {
              // cout << "opt : [" << opt << "] val : [" << val << "]" << endl;

              if (opt == "-G" || opt == "--gcc")
              {
                 add_list (options, gcc_options (val));
              }

              else if (opt == "-A" || opt == "--gcc-all")
              {
                 add_list (options, gcc_options (val, true));
              }

              else if (opt == "-P" || opt == "--pkg")
              {
                 add_list (options, pkg_options (val, "--cflags --libs"));
              }

              else if (opt == "--pkg-cflags")
              {
                 add_list (options, pkg_options (val, "--cflags"));
              }

              else if (opt == "--pkg-libs")
              {
                 add_list (options, pkg_options (val, "--libs"));
              }

              else if (opt == "-R")
              {
                 options.push_back ("-Wl,-rpath -Wl," + val);
              }

              else if (opt == "-J"|| opt == "--jit")
              {
                 add_list (options, common_cflags ());
              }

              else
              {
                 options.push_back (opt + val);
              }
           }
       }

   }
}

/* ---------------------------------------------------------------------- */

string read_comments (string file_name)
// read compile : options from source file
{
    string result = "";
    ifstream f (file_name.c_str ());
    if (f.good ())
    {
        string line;

        while (std::getline (f, line))
        {
            // cout << "line [" << line << "]" << endl;
            int len = line.length ();
            int i = 0;
            while (i < len && line[i] <= ' ') i++;
            if (i+1 < len && line[i] == '/' && line[i+1] == '/')
            {
                // cout << "point 1" << endl;
                i += 2;
                while (i < len && line[i] <= ' ') i++;
                if (i+6 < len &&
                    line[i] == 'c' &&
                    line[i+1] == 'o'&&
                    line[i+2] == 'm' &&
                    line[i+3] == 'p' &&
                    line[i+4] == 'i' &&
                    line[i+5] == 'l' &&
                    line[i+6] == 'e' )
                {
                   // cout << "point 2" << endl;
                   i += 7;
                   while (i < len && line[i] <= ' ') i++;
                   if (i < len && line[i] <= ':')
                   {
                       i++;
                       while (i < len && line[i] <= ' ') i++;
                       // cout << "point 3" << endl;
                       result += " " + line.substr (i);
                   }
                }
            }
        }

        f.close ();
    }
    // cout << "COMMENTS [" << result << "]" << endl;
    return result;
}

/* ---------------------------------------------------------------------- */

void split_name_ext (const string file_name, string & name, string & ext)
{
    int len = file_name.length ();
    int inx = len-1;

    while (inx >= 0 &&
           file_name [inx] != '.' &&
           file_name [inx] != '/' &&
           file_name [inx] != '\\')
    {
       inx --;
    }

    if (inx >= 0 && file_name [inx] == '.')
    {
        name = file_name.substr (0, inx);
        ext = file_name.substr (inx+1, len-inx-1);
    }
    else
    {
        name = file_name;
        ext = "";
    }
}

void split_dir_name (const string file_name, string & dir, string & name)
{
    int len = file_name.length ();
    int inx = len-1;

    while (inx >= 0 &&
           file_name [inx] != '/' &&
           file_name [inx] != '\\')
    {
       inx --;
    }

    if (inx >= 0)
    {
        dir = file_name.substr (0, inx);
        name = file_name.substr (inx+1, len-inx-1);
    }
    else
    {
        dir = "";
        name = file_name;
    }
}

bool file_exists (string file_name)
{
    bool result = false;
    ifstream f (file_name.c_str ());
    if (f.good ())
    {
       result = true;
       f.close ();
    }
    return result;
}

void option_file_name (string file_name, string & opt_file_name)
{
    string name;
    string ext;
    split_name_ext (file_name, name, ext);
    opt_file_name = name + ".opt";

    /*
    if (ext == ".opt")
    {
       file_name = name + ".t"; // !?
       if (! file_exists (file_name))
          file_name = name + ".cc"; // !?
    }
    */
}

/* ---------------------------------------------------------------------- */

/*
void change_file_name (string & file_name)
{
    string name;
    string ext;
    split_name_ext (file_name, name, ext);

    if (ext == ".opt")
    {
       file_name = name + ".t"; // !?
       if (! file_exists (file_name))
          file_name = name + ".cc"; // !?
    }
}
*/

void change_file_name (QString & file_name)
{
    // cout << "change_file_name " << file_name.toStdString () << endl;
    QFileInfo fi (file_name);
    if (fi.suffix () == "opt")
    {
       QString file_name_2 = fi.absolutePath() + "/" + fi.completeBaseName () + ".t"; // !?
       QFileInfo fi2 (file_name_2);
       if (fi2.exists ())
          file_name =  fi.absolutePath() + "/" + fi.completeBaseName () + ".cc"; // !?
    }
    // cout << "result " << file_name.toStdString () << endl;
}

/* ---------------------------------------------------------------------- */

#if 0
void read_option_file (string file_name, string_list & options, string_list & directives)
// read directives and options
{
   CharInput input;
   input.open (file_name);
   input.getCh ();
   while (input.inpCh != 0)
   {
       while (input.inpCh != 0 && input.inpCh <= ' ') input.getCh();

       if (input.inpCh == '#')
       {
           // directive
           string txt = charToStr (input.inpCh);
           input.getCh ();
           while (input.inpCh != 0 && input.inpCh != lf)
           {
               if (input.inpCh >= ' ')
                   txt += input.inpCh;
               input.getCh();
           }
           directives.push_back (txt);;
       }
       else if (input.inpCh == '-' || input.inpCh == '$' || input.inpCh == '`')
       {
           // options
           string txt = "";
           while (input.inpCh != 0 && input.inpCh != lf)
           {
               if (input.inpCh >= ' ')
                   txt += input.inpCh;
               input.getCh();
           }
           options.push_back (txt);
       }
       else
       {
           // skip another lines
           while (input.inpCh != 0 && input.inpCh != lf)
              input.getCh();
       }
   }
   // input.close ();
}
#endif

void read_option_file (string file_name, string & options, string_list & directives)
// read directives and options
{
   CharInput input;
   input.open (file_name);
   input.getCh ();
   while (input.inpCh != 0)
   {
       while (input.inpCh != 0 && input.inpCh <= ' ') input.getCh();

       if (input.inpCh == '#')
       {
           // directive
           string txt = charToStr (input.inpCh);
           input.getCh ();
           while (input.inpCh != 0 && input.inpCh != lf)
           {
               if (input.inpCh >= ' ')
                   txt += input.inpCh;
               input.getCh();
           }
           directives.push_back (txt);;
       }
       else if (input.inpCh == '-' || input.inpCh == '$' || input.inpCh == '`')
       {
           // options
           string txt = "";
           while (input.inpCh != 0 && input.inpCh != lf)
           {
               if (input.inpCh >= ' ')
                   txt += input.inpCh;
               input.getCh();
           }

           if (options != "") options = options + " ";
           options = options + txt;
       }
       else
       {
           // skip another lines
           while (input.inpCh != 0 && input.inpCh != lf)
              input.getCh();
       }
   }
   // input.close ();
}

/* ---------------------------------------------------------------------- */

void get_options (string file_name, string_list & options, string_list & directives)
{
   string comments = read_comments (file_name);
   evaluate_options (options, comments);

   string_list list;

   string opt_file_name;
   option_file_name (file_name, opt_file_name);

   if (file_exists (opt_file_name))
   {
      string text;
      string_list directives;
      read_option_file (opt_file_name, text, directives);
      evaluate_options (options, text);
   }
}

string_list file_options (string file_name)
{
   string_list options;
   string_list directives;
   get_options (file_name, options, directives);
   return options;
}

void read_options (EnvInput & lexer)
{
   string_list options;
   string_list directives;
   get_options (lexer.getFileName (), options, directives);

   // options to lexer
   int cnt = options.size ();
   for (int inx = 0; inx < cnt; inx ++)
   {
      get_lexer_options (lexer, options [inx]); // -I and -D ... to lexer
   }

   // read directives
   string txt = list_to_string (directives);
   lexer.openString (txt);
   while (! lexer.isEof ())
       lexer.nextToken ();
   lexer.close ();
}

/* ---------------------------------------------------------------------- */

// prog/ext/ckit/proc.cc : exec_options, show_mem_info, show_glibc_memory_info, show_proc_memory_info, directory_size_as_text
// prog/src/code/opt.cc : add_all_env_variables, add_incl_dirs, ReadOneSetupFile

/* ---------------------------------------------------------------------- */

CLOSE_NAMESPACE

// kate: indent-width 1; show-tabs true; replace-tabs true; remove-trailing-spaces all
