#pragma once

#include <_cheader.h>

_Begin_C_Header

/* Currently unused... */
#define RTLD_LAZY   (1 << 0)
#define RTLD_NOW    (1 << 1)
#define RTLD_GLOBAL (1 << 2)

#define RTLD_DEFAULT ((void*)0)

/* Provided by ld.so, but also defined by libc.so for linking */
extern void * dlopen(const char *, int);
extern int dlclose(void *);
extern void * dlsym(void *, const char *);
extern char * dlerror(void);

_End_C_Header
#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat (Qt 4.4.3 port): dl flags */
#ifndef RTLD_LAZY
#define RTLD_LAZY 1
#define RTLD_NOW 2
#define RTLD_LOCAL 0
#define RTLD_GLOBAL 256
#define RTLD_DEFAULT ((void *) 0)
#define RTLD_NEXT ((void *) -1)
extern void * dlopen (const char *, int);
extern int dlclose (void *);
extern char * dlerror (void);
#endif

#ifndef RTLD_LOCAL
#define RTLD_LOCAL 0
#endif
#ifndef RTLD_GLOBAL
#define RTLD_GLOBAL 256
#endif
#ifndef RTLD_DEFAULT
#define RTLD_DEFAULT ((void *) 0)
#endif
#ifndef RTLD_NEXT
#define RTLD_NEXT ((void *) -1)
#endif

#ifdef __cplusplus
}
#endif
