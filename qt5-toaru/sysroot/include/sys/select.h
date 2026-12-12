#ifndef _SYS_SELECT_H
#define _SYS_SELECT_H
#include <sys/types.h>
#include <sys/time.h>
#include <signal.h>
#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat: fd_set comes from sys/types.h (FD_SETSIZE 64, fds_bits[1] = 32 fds) */
#define FD_ZERO(s) do { (s)->fds_bits [0] = 0; } while (0)
#define FD_SET(d,s) ((s)->fds_bits [0] |= (1u << (d)))
#define FD_CLR(d,s) ((s)->fds_bits [0] &= ~(1u << (d)))
#define FD_ISSET(d,s) (((s)->fds_bits [0] & (1u << (d))) != 0)
#undef __FD_SETSIZE
#define __FD_SETSIZE FD_SETSIZE
extern int select (int nfds, fd_set * readfds, fd_set * writefds, fd_set * exceptfds, struct timeval * timeout);
extern int pselect (int nfds, fd_set * readfds, fd_set * writefds, fd_set * exceptfds, const struct timespec * timeout, const sigset_t * sigmask);
#ifdef __cplusplus
}
#endif
#endif /* _SYS_SELECT_H */
