#pragma once

#include <_cheader.h>
#include <stdint.h>

_Begin_C_Header

typedef struct __pthread * pthread_t;
typedef unsigned int pthread_attr_t;

typedef struct {
	int volatile atomic_lock;
	int volatile readers;
	int writerPid;
} pthread_rwlock_t;

extern int pthread_create(pthread_t * thread, pthread_attr_t * attr, void *(*start_routine)(void *), void * arg);
extern void pthread_exit(void * value);
extern int pthread_kill(pthread_t thread, int sig);

extern int clone(uintptr_t,uintptr_t,void*);
extern int gettid();

extern void pthread_cleanup_push(void (*routine)(void *), void *arg);
extern void pthread_cleanup_pop(int execute);

typedef int volatile pthread_mutex_t;
typedef int pthread_mutexattr_t;

extern int pthread_join(pthread_t thread, void **retval);

#define PTHREAD_MUTEX_INITIALIZER 0

extern int pthread_mutex_lock(pthread_mutex_t *mutex);
extern int pthread_mutex_trylock(pthread_mutex_t *mutex);
extern int pthread_mutex_unlock(pthread_mutex_t *mutex);
extern int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr);
extern int pthread_mutex_destroy(pthread_mutex_t *mutex);

extern int pthread_attr_init(pthread_attr_t *attr);
extern int pthread_attr_destroy(pthread_attr_t *attr);

extern int pthread_rwlock_init(pthread_rwlock_t * lock, void * args);
extern int pthread_rwlock_wrlock(pthread_rwlock_t * lock);
extern int pthread_rwlock_rdlock(pthread_rwlock_t * lock);
extern int pthread_rwlock_unlock(pthread_rwlock_t * lock);
extern int pthread_rwlock_destroy(pthread_rwlock_t * lock);

_End_C_Header

#include <time.h>
#ifdef __cplusplus
extern "C" {
#endif
/* --- ToaruOS compat (Qt 4.4.3 port): condition variables over mutex+yield --- */
typedef struct __toaru_cond * pthread_cond_t;
#define PTHREAD_COND_INITIALIZER ((pthread_cond_t) 0)
extern int pthread_cond_init (pthread_cond_t * cond, const void * attr);
extern int pthread_cond_destroy (pthread_cond_t * cond);
extern int pthread_cond_wait (pthread_cond_t * cond, pthread_mutex_t * mutex);
extern int pthread_cond_timedwait (pthread_cond_t * cond, pthread_mutex_t * mutex, const struct timespec * abstime);
extern int pthread_cond_signal (pthread_cond_t * cond);
extern int pthread_cond_broadcast (pthread_cond_t * cond);
typedef int pthread_once_t;
typedef unsigned int pthread_key_t;
#define PTHREAD_ONCE_INIT 0
extern pthread_t pthread_self (void);
extern int pthread_key_create (pthread_key_t *, void (*) (void *));
extern int pthread_key_delete (pthread_key_t);
extern void * pthread_getspecific (pthread_key_t);
extern int pthread_setspecific (pthread_key_t, const void *);
extern int pthread_once (pthread_once_t *, void (*) (void));
/* ToaruOS compat (Qt 4.4.3 port): cancellation stubs */
#define PTHREAD_CANCEL_ENABLE 0
#define PTHREAD_CANCEL_DISABLE 1
#define PTHREAD_CANCEL_DEFERRED 0
#define PTHREAD_CANCEL_ASYNCHRONOUS 1
extern int pthread_setcancelstate (int, int *);
extern int pthread_setcanceltype (int, int *);
extern void pthread_testcancel (void);
#define PTHREAD_CREATE_DETACHED 1
#define PTHREAD_CREATE_JOINABLE 0
extern int pthread_attr_setdetachstate (pthread_attr_t *, int);
extern int pthread_attr_getdetachstate (const pthread_attr_t *, int *);
extern int pthread_detach (pthread_t);
extern int pthread_attr_setscope (pthread_attr_t *, int);
extern int pthread_attr_setstacksize (pthread_attr_t *, size_t);
#define PTHREAD_INHERIT_SCHED 0
#define PTHREAD_EXPLICIT_SCHED 1
extern int pthread_attr_setinheritsched (pthread_attr_t *, int);
extern int pthread_cancel (pthread_t);
extern int pthread_attr_getinheritsched (const pthread_attr_t *, int *);

/* --- ToaruOS compat (Qt 5.6 port): condition variable attributes --- */
typedef int pthread_condattr_t;
extern int pthread_condattr_init (pthread_condattr_t *);
extern int pthread_condattr_destroy (pthread_condattr_t *);
extern int pthread_condattr_setclock (pthread_condattr_t *, clockid_t);
extern int pthread_condattr_getclock (const pthread_condattr_t *, clockid_t *);
/* Qt/libstdc++ ask for these even though ToaruOS mutexes ignore attributes */
#define PTHREAD_MUTEX_NORMAL 0
#define PTHREAD_MUTEX_RECURSIVE 1
#define PTHREAD_MUTEX_ERRORCHECK 2
#define PTHREAD_MUTEX_DEFAULT PTHREAD_MUTEX_NORMAL
extern int pthread_mutexattr_init (pthread_mutexattr_t *);
extern int pthread_mutexattr_destroy (pthread_mutexattr_t *);
extern int pthread_mutexattr_settype (pthread_mutexattr_t *, int);
extern int pthread_mutexattr_gettype (const pthread_mutexattr_t *, int *);
extern int pthread_attr_getstacksize (const pthread_attr_t *, size_t *);

#ifdef __cplusplus
}
#endif
