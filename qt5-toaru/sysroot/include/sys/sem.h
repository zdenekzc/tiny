#include <stddef.h>
#ifndef _SYS_SEM_H
#define _SYS_SEM_H
#include <sys/ipc.h>
struct sembuf { unsigned short sem_num; short sem_op; short sem_flg; };

#define IPC_RMID 0
#define IPC_SET 1
#define IPC_STAT 2
#define GETVAL 12
#define SETVAL 16

#ifndef SEM_UNDO
#define SEM_UNDO 0x1000
#define IPC_CREAT 01000
#endif

#ifdef __cplusplus
extern "C" {
#endif
extern int semget (key_t, int, int);
extern int semop (int, struct sembuf *, size_t);
extern int semctl (int, int, int, ...);
extern key_t ftok (const char *, int);
#ifdef __cplusplus
}
#endif

#endif
