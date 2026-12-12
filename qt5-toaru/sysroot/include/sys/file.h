#ifndef _SYS_FILE_H
#define _SYS_FILE_H
/* ToaruOS compat (Qt 5.6 port): no flock(); qlockfile_unix.cpp then uses the
   fcntl(F_SETLK) fallback because LOCK_EX/LOCK_NB stay undefined here. */
#endif
