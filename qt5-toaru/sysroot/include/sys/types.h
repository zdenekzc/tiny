#pragma once

#include <_cheader.h>
#include <limits.h>

_Begin_C_Header

typedef int gid_t;
typedef int uid_t;
typedef unsigned long dev_t;
typedef unsigned long ino_t;
typedef int mode_t;
typedef int caddr_t;

typedef unsigned short nlink_t;

typedef unsigned long blksize_t;
typedef unsigned long blkcnt_t;

typedef long off_t;
typedef long time_t;
typedef long clock_t;

#define __need_size_t
#include <stddef.h>

typedef long ssize_t;

typedef unsigned long useconds_t;
typedef long suseconds_t;
typedef int pid_t;

#define FD_SETSIZE 64 /* compatibility with newlib */
typedef unsigned int fd_mask;
typedef struct _fd_set {
    fd_mask fds_bits[1]; /* should be 64 bits */
} fd_set;

_End_C_Header

#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat (Qt 4.4.3 port): fd_set operations like glibc's sys/select.h */
#ifndef FD_ZERO
#define FD_ZERO(s) do { (s)->fds_bits [0] = 0; } while (0)
#define FD_SET(d,s) ((s)->fds_bits [0] |= (1u << (d)))
#define FD_CLR(d,s) ((s)->fds_bits [0] &= ~(1u << (d)))
#define FD_ISSET(d,s) (((s)->fds_bits [0] & (1u << (d))) != 0)
#endif

/* ToaruOS compat: select declarations (glibc via sys/select.h) */
struct timeval;
extern int select (int, fd_set *, fd_set *, fd_set *, struct timeval *);

#ifdef __cplusplus
}
#endif
