#ifndef _SYS_SYSCALL_H
#ifdef __cplusplus
extern "C" {
#endif
#define _SYS_SYSCALL_H
#define SYS_gettid 186
long syscall (long, ...);
#endif

#ifdef __cplusplus
}
#endif
