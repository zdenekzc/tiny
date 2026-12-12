#pragma once
#include <stddef.h>
#include <sys/types.h>

/* Nothing here, we don't have an mmap implementation yet? */
#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat (Qt 4.4.3 port): mmap flags */
#ifndef PROT_READ
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 16
#define MAP_ANONYMOUS 32
#define MAP_ANON MAP_ANONYMOUS
#define MAP_FAILED ((void *) -1)
extern void * mmap (void *, size_t, int, int, int, long);
extern int munmap (void *, size_t);
extern int mprotect (void *, size_t, int);
#endif

#ifndef PROT_READ
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#endif
#ifndef MAP_PRIVATE
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_ANONYMOUS 32
#define MAP_ANON MAP_ANONYMOUS
#define MAP_FAILED ((void *) -1)
#endif

#ifndef MAP_FILE
#define MAP_FILE 0
#endif

#ifdef __cplusplus
}
#endif
