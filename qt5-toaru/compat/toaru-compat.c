/* toaru-compat.c - Qt 5.6 port shims for ToaruOS.
 *
 * Adapted from the Qt 4.4.3 port (toaru-qt/compat/toaru-compat.c): condition
 * variables over mutex+yield, select/pselect over poll, mmap over
 * malloc+pread, and stubs for interfaces ToaruOS does not implement.
 *
 * Qt 5 additions: pthread_condattr (QWaitCondition), pthread_mutexattr and
 * semaphore stubs (libstdc++ / QtSystemSemaphore), and a few declarations
 * the Qt 5 sources reference unconditionally.
 */
#include <pthread.h>
#include <wchar.h>
#include <sys/select.h>
#include <sys/ipc.h>
#include <sys/vfs.h>
#include <execinfo.h>
#include <stdlib.h>
#include <unistd.h>
#include <poll.h>
#include <sched.h>
#include <errno.h>
#include <sys/time.h>
#include <string.h>
#include <time.h>

struct __toaru_cond { pthread_mutex_t lock; unsigned gen; };

int pthread_cond_init (pthread_cond_t * c, const void * a)
{
   struct __toaru_cond * n = (struct __toaru_cond *) malloc (sizeof *n);
   (void) a;
   if (n == NULL) return ENOMEM;
   n->lock = 0; n->gen = 0; *c = n;
   return 0;
}

int pthread_cond_destroy (pthread_cond_t * c)
{
   if (*c != NULL) free (*c);
   *c = NULL;
   return 0;
}

static void cond_sleep (void) { sched_yield (); usleep (1000); }

int pthread_cond_wait (pthread_cond_t * c, pthread_mutex_t * m)
{
   struct __toaru_cond * n = *c;
   unsigned g;
   pthread_mutex_lock (&n->lock); g = n->gen; pthread_mutex_unlock (&n->lock);
   pthread_mutex_unlock (m);
   for (;;)
   {
      pthread_mutex_lock (&n->lock);
      if (n->gen != g) { pthread_mutex_unlock (&n->lock); break; }
      pthread_mutex_unlock (&n->lock);
      cond_sleep ();
   }
   pthread_mutex_lock (m);
   return 0;
}

int pthread_cond_timedwait (pthread_cond_t * c, pthread_mutex_t * m, const struct timespec * abstime)
{
   struct __toaru_cond * n = *c;
   unsigned g;
   struct timeval now;
   pthread_mutex_lock (&n->lock); g = n->gen; pthread_mutex_unlock (&n->lock);
   pthread_mutex_unlock (m);
   for (;;)
   {
      pthread_mutex_lock (&n->lock);
      if (n->gen != g) { pthread_mutex_unlock (&n->lock); break; }
      pthread_mutex_unlock (&n->lock);
      gettimeofday (&now, NULL);
      if (abstime != NULL &&
          (now.tv_sec > abstime->tv_sec ||
           (now.tv_sec == abstime->tv_sec && now.tv_usec >= abstime->tv_nsec / 1000)))
      {
         pthread_mutex_lock (m);
         return ETIMEDOUT;
      }
      cond_sleep ();
   }
   pthread_mutex_lock (m);
   return 0;
}

int pthread_cond_signal (pthread_cond_t * c)
{
   struct __toaru_cond * n = *c;
   pthread_mutex_lock (&n->lock); n->gen ++; pthread_mutex_unlock (&n->lock);
   return 0;
}

int pthread_cond_broadcast (pthread_cond_t * c) { return pthread_cond_signal (c); }

/* condition variable attributes (Qt 5 QWaitCondition initialises them) */
int pthread_condattr_init (pthread_condattr_t * a) { if (a) *a = 0; return 0; }
int pthread_condattr_destroy (pthread_condattr_t * a) { (void) a; return 0; }
int pthread_condattr_setclock (pthread_condattr_t * a, clockid_t c) { (void) a; (void) c; return 0; }
int pthread_condattr_getclock (const pthread_condattr_t * a, clockid_t * c) { (void) a; if (c) *c = CLOCK_REALTIME; return 0; }

/* pthread mutex attributes: ToaruOS mutexes are plain non-recursive locks */
int pthread_mutexattr_init (pthread_mutexattr_t * a) { if (a) *a = 0; return 0; }
int pthread_mutexattr_destroy (pthread_mutexattr_t * a) { (void) a; return 0; }
int pthread_mutexattr_settype (pthread_mutexattr_t * a, int t) { if (a) *a = t; return 0; }
int pthread_mutexattr_gettype (const pthread_mutexattr_t * a, int * t) { if (t) *t = a ? *a : 0; return 0; }
int pthread_attr_getstacksize (const pthread_attr_t * a, size_t * s) { (void) a; if (s) *s = 1024 * 1024; return 0; }

/* select/pselect over poll */
int select (int nfds, fd_set * readfds, fd_set * writefds, fd_set * exceptfds, struct timeval * timeout)
{
   struct pollfd pfd [32];
   int map [32];
   int cnt = 0, fd, i, found = 0, ms = -1;
   if (nfds > 32) nfds = 32;  /* toaru fd_set: 32 bitu */
   for (fd = 0; fd < nfds; fd ++)
   {
      short ev = 0;
      if (readfds != NULL && FD_ISSET (fd, readfds)) ev |= POLLIN;
      if (writefds != NULL && FD_ISSET (fd, writefds)) ev |= POLLOUT;
      if (exceptfds != NULL && FD_ISSET (fd, exceptfds)) ev |= POLLPRI;
      if (ev != 0) { pfd [cnt].fd = fd; pfd [cnt].events = ev; pfd [cnt].revents = 0; map [cnt] = fd; cnt ++; }
   }
   if (timeout != NULL) ms = (int) (timeout->tv_sec * 1000 + timeout->tv_usec / 1000);
   i = poll (pfd, cnt, ms);
   if (i <= 0) return i;
   if (readfds != NULL) FD_ZERO (readfds);
   if (writefds != NULL) FD_ZERO (writefds);
   if (exceptfds != NULL) FD_ZERO (exceptfds);
   for (i = 0; i < cnt; i ++)
      if (pfd [i].revents != 0)
      {
         int f = map [i];
         if (readfds != NULL && (pfd [i].revents & (POLLIN | POLLHUP | POLLERR))) { FD_SET (f, readfds); found ++; }
         if (writefds != NULL && (pfd [i].revents & (POLLOUT | POLLHUP | POLLERR))) { FD_SET (f, writefds); found ++; }
         if (exceptfds != NULL && (pfd [i].revents & POLLERR)) { FD_SET (f, exceptfds); found ++; }
      }
   return found;
}

int pselect (int nfds, fd_set * readfds, fd_set * writefds, fd_set * exceptfds,
             const struct timespec * timeout, const sigset_t * sigmask)
{
   struct timeval tv, * ptv = NULL;
   (void) sigmask;
   if (timeout != NULL) { tv.tv_sec = timeout->tv_sec; tv.tv_usec = timeout->tv_nsec / 1000; ptv = &tv; }
   return select (nfds, readfds, writefds, exceptfds, ptv);
}

/* stubs */
int statfs (const char * p, struct statfs * s) { (void) p; (void) s; return -1; }
int fstatfs (int fd, struct statfs * s) { (void) fd; (void) s; return -1; }
int backtrace (void ** b, int n) { (void) b; (void) n; return 0; }
char ** backtrace_symbols (void * const * b, int n) { (void) b; (void) n; return NULL; }
void backtrace_symbols_fd (void * const * b, int n, int fd) { (void) b; (void) n; (void) fd; }
long syscall (long n, ...) { (void) n; errno = ENOSYS; return -1; }

/* pthread_self/keys/once over ToaruOS gettid */
#include <sys/types.h>
extern int gettid (void);

pthread_t pthread_self (void) { return (pthread_t) (long) gettid (); }

typedef void (*toaru_dtor_t) (void *);
#define TOARU_KEYS 64
static struct { int used; toaru_dtor_t dtor; } toaru_key [TOARU_KEYS];
#define TOARU_TLS 256
static struct { int key, tid; void * value; } toaru_tls [TOARU_TLS];

int pthread_key_create (pthread_key_t * key, toaru_dtor_t dtor)
{
   int i;
   for (i = 0; i < TOARU_KEYS; i ++)
      if (! toaru_key [i].used) { toaru_key [i].used = 1; toaru_key [i].dtor = dtor; *key = i + 1; return 0; }
   return 11; /* EAGAIN */
}
int pthread_key_delete (pthread_key_t key) { if (key > 0 && key <= TOARU_KEYS) toaru_key [key - 1].used = 0; return 0; }
void * pthread_getspecific (pthread_key_t key)
{
   int i, tid = gettid ();
   for (i = 0; i < TOARU_TLS; i ++)
      if (toaru_tls [i].key == (int) key && toaru_tls [i].tid == tid) return toaru_tls [i].value;
   return NULL;
}
int pthread_setspecific (pthread_key_t key, const void * value)
{
   int i, tid = gettid ();
   for (i = 0; i < TOARU_TLS; i ++)
      if (toaru_tls [i].key == (int) key && toaru_tls [i].tid == tid) { toaru_tls [i].value = (void *) value; return 0; }
   for (i = 0; i < TOARU_TLS; i ++)
      if (toaru_tls [i].key == 0) { toaru_tls [i].key = (int) key; toaru_tls [i].tid = tid; toaru_tls [i].value = (void *) value; return 0; }
   return 12; /* ENOMEM */
}

static pthread_mutex_t once_lock = 0;
static struct { int done; int inx; } toaru_once [64];
int pthread_once (pthread_once_t * once, void (* init) (void))
{
   int id = (int) (long) once;
   int slot = id % 64;
   pthread_mutex_lock (& once_lock);
   if (! toaru_once [slot].done || toaru_once [slot].inx != id)
   { toaru_once [slot].done = 1; toaru_once [slot].inx = id; pthread_mutex_unlock (& once_lock); init (); return 0; }
   pthread_mutex_unlock (& once_lock);
   return 0;
}

int rand_r (unsigned int * seed)
{
   unsigned int next = *seed;
   next = next * 1103515245 + 12345;
   *seed = next;
   return (int) ((next >> 16) & 0x7fff);
}

/* cancellation stubs (ToaruOS) */
int pthread_setcancelstate (int state, int * old) { if (old) *old = PTHREAD_CANCEL_ENABLE; (void) state; return 0; }
int pthread_setcanceltype (int type, int * old) { if (old) *old = PTHREAD_CANCEL_DEFERRED; (void) type; return 0; }
void pthread_testcancel (void) { }

/* sysconf / pthread attr stubs (ToaruOS) */
long sysconf (int n)
{
    /* ToaruOS times() returns microseconds (arch_perf_timer()/cpu_mhz) */
    if (n == _SC_CLK_TCK) return 1000000;
    if (n == _SC_NPROCESSORS_ONLN || n == _SC_NPROCESSORS_CONF) return 1;
    if (n == 30 /* _SC_PAGESIZE */) return 4096;
    return -1;
}
int pthread_attr_setdetachstate (pthread_attr_t * a, int s) { (void) a; (void) s; return 0; }
int pthread_attr_getdetachstate (const pthread_attr_t * a, int * s) { (void) a; if (s) *s = 0; return 0; }
int pthread_detach (pthread_t t) { (void) t; return 0; }
int pthread_attr_setscope (pthread_attr_t * a, int s) { (void) a; (void) s; return 0; }
int pthread_attr_setstacksize (pthread_attr_t * a, size_t s) { (void) a; (void) s; return 0; }

/* inotify stubs (ToaruOS: the file system watcher is not used) */
int inotify_init (void) { errno = ENOSYS; return -1; }
int inotify_add_watch (int fd, const char * p, unsigned int m) { (void) fd; (void) p; (void) m; errno = ENOSYS; return -1; }
int inotify_rm_watch (int fd, int wd) { (void) fd; (void) wd; errno = ENOSYS; return -1; }

/* mmap emulation (ToaruOS has no file mapping): a private mapping is an allocation
   filled with the file contents (fonts and images are mapped read-only) */
#include <sys/mman.h>
void * mmap (void * a, size_t l, int prot, int flags, int fd, long o)
{
    (void) a; (void) prot;
    if (l == 0) l = 1;
    void * p = malloc (l);
    if (! p) return MAP_FAILED;
    if (fd >= 0 && ! (flags & MAP_ANONYMOUS))
    {
        if (pread (fd, p, l, o) < 0) { free (p); return MAP_FAILED; }
    }
    else memset (p, 0, l);
    return p;
}
int munmap (void * a, size_t l) { (void) l; free (a); return 0; }
int mprotect (void * a, size_t l, int p) { (void) a; (void) l; (void) p; return 0; }
int pthread_attr_setinheritsched (pthread_attr_t * a, int s) { (void) a; (void) s; return 0; }
int pthread_attr_getinheritsched (const pthread_attr_t * a, int * s) { (void) a; if (s) *s = 0; return 0; }
int pthread_cancel (pthread_t t) { (void) t; return 0; }

int getpagesize (void) { return 4096; }
key_t ftok (const char * p, int id) { (void) p; return id; }

/* shared memory stubs (ToaruOS) */
int shmget (int k, size_t s, int f) { (void) k; (void) s; (void) f; errno = ENOSYS; return -1; }
void * shmat (int id, const void * a, int f) { (void) id; (void) a; (void) f; errno = ENOSYS; return (void *) -1; }
int shmctl (int id, int c, struct shmid_ds * d) { (void) id; (void) c; (void) d; errno = ENOSYS; return -1; }
int shmdt (const void * a) { (void) a; errno = ENOSYS; return -1; }

/* System V semaphores (QtSystemSemaphore, only referenced, never used) */
int semget (key_t k, int n, int f) { (void) k; (void) n; (void) f; errno = ENOSYS; return -1; }
int semop (int id, struct sembuf * b, size_t n) { (void) id; (void) b; (void) n; errno = ENOSYS; return -1; }
int semctl (int id, int n, int c, ...) { (void) id; (void) n; (void) c; errno = ENOSYS; return -1; }

/* time/fenv stubs (ToaruOS) */
#include <fenv.h>
void tzset (void) { }
char * tzname [2] = { (char *) "UTC", (char *) "UTC" };
long timezone = 0;
int daylight = 0;
int fegetenv (fenv_t * e) { (void) e; return 0; }
int fesetenv (const fenv_t * e) { (void) e; return 0; }
int feholdexcept (fenv_t * e) { (void) e; return 0; }
int feupdateenv (const fenv_t * e) { (void) e; return 0; }
int fegetround (void) { return 0; }
int fesetround (int r) { (void) r; return 0; }
int feclearexcept (int e) { (void) e; return 0; }
int fetestexcept (int e) { (void) e; return 0; }
int feraiseexcept (int e) { (void) e; return 0; }

/* group and sincos stubs (ToaruOS libc has getpwuid, neither getgrgid nor sincos) */
#include <grp.h>
#include <math.h>
struct group * getgrgid (gid_t g) { (void) g; return 0; }
struct group * getgrnam (const char * n) { (void) n; return 0; }
void sincos (double x, double * s, double * c) { *s = sin (x); *c = cos (x); }
void sincosf (float x, float * s, float * c) { *s = (float) sin (x); *c = (float) cos (x); }

/* dirfd for the file system code (no descriptor behind DIR in ToaruOS) */
struct __dirstream;
int dirfd (struct __dirstream * d) { (void) d; return -1; }

/* ToaruOS libc has no nanosleep (Qt 5's QElapsedTimer calls it) */
int nanosleep (const struct timespec * req, struct timespec * rem)
{
    long usec;
    if (! req) { errno = EFAULT; return -1; }
    usec = (long) req->tv_sec * 1000000L + (long) req->tv_nsec / 1000L;
    while (usec > 0)
    {
        long chunk = usec > 100000 ? 100000 : usec;
        usleep (chunk);
        usec -= chunk;
    }
    if (rem) { rem->tv_sec = 0; rem->tv_nsec = 0; }
    return 0;
}

/* wchar collation (Qt 5 QCollator; ToaruOS has only comparison) */
int wcscoll (const wchar_t * s1, const wchar_t * s2) { return wcscmp (s1, s2); }
size_t wcsxfrm (wchar_t * dest, const wchar_t * src, size_t n)
{
    size_t len = wcslen (src);
    if (n > 0)
    {
        size_t copy = len < n ? len : n;
        wcsncpy (dest, src, copy);
        if (copy < n) dest [copy] = 0;
    }
    return len;
}

/* thread-safe passwd/group lookups (ToaruOS has the non-_r variants only) */
#include <pwd.h>
int getpwuid_r (uid_t uid, struct passwd * pwd, char * buf, size_t buflen, struct passwd ** result)
{
    struct passwd * p = getpwuid (uid);
    (void) buf; (void) buflen;
    if (! p) { if (result) *result = NULL; return 0; }
    if (pwd) *pwd = *p;
    if (result) *result = pwd;
    return 0;
}
int getpwnam_r (const char * name, struct passwd * pwd, char * buf, size_t buflen, struct passwd ** result)
{
    struct passwd * p = getpwnam (name);
    (void) buf; (void) buflen;
    if (! p) { if (result) *result = NULL; return 0; }
    if (pwd) *pwd = *p;
    if (result) *result = pwd;
    return 0;
}
int getgrgid_r (gid_t gid, struct group * grp, char * buf, size_t buflen, struct group ** result)
{
    struct group * g = getgrgid (gid);
    (void) buf; (void) buflen;
    if (! g) { if (result) *result = NULL; return 0; }
    if (grp) *grp = *g;
    if (result) *result = grp;
    return 0;
}

/* ToaruOS has no fsync/fdatasync; writes go straight to the file server */
int fsync (int fd) { (void) fd; return 0; }
int fdatasync (int fd) { (void) fd; return 0; }

/* ToaruOS has no statvfs (Qt 5 QStorageInfo) */
#include <sys/statvfs.h>
int statvfs (const char * path, struct statvfs * buf) { (void) path; (void) buf; errno = ENOSYS; return -1; }
int fstatvfs (int fd, struct statvfs * buf) { (void) fd; (void) buf; errno = ENOSYS; return -1; }

/* gcc_local's libstdc++.so.6 does not export __cxa_call_terminate (static
   libstdc++.a has it in eh_call.o).  Qt objects carry cleanup regions that
   reference it, but Qt is built with -fno-exceptions, so it is never called. */
void __cxa_call_terminate (void * exc) { (void) exc; abort (); }
