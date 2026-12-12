#pragma once

#include <_cheader.h>
#include <stddef.h>
#include <sys/types.h>
#include <sys/ipc.h>

_Begin_C_Header
extern void * shm_obtain(const char * path, size_t * size);
extern int shm_release(const char * path);
_End_C_Header

#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat (Qt 4.4.3 port): shared memory (not available) */
#ifndef SHM_RDONLY
#define SHM_RDONLY 010000
#define SHM_RND 020000
#define SHM_R 0400
#define SHM_W 0200
#endif
#ifndef _SHMID_DS
#define _SHMID_DS
struct ipc_perm { unsigned int uid, gid, mode; };
struct shmid_ds { struct ipc_perm shm_perm; size_t shm_segsz; int shm_lpid, shm_cpid; unsigned long shm_nattch, shm_atime, shm_dtime, shm_ctime; };
#endif
extern int shmget (key_t, size_t, int);
extern void * shmat (int, const void *, int);
extern int shmctl (int, int, struct shmid_ds *);
extern int shmdt (const void *);

#ifdef __cplusplus
}
#endif
