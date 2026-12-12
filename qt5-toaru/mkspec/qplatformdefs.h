/****************************************************************************
**
** qplatformdefs.h for ToaruOS, based on the Haiku/offline POSIX spec.
**
** ToaruOS has no <features.h> and none of the Linux-only interfaces, so this
** intentionally avoids the linux-g++ qplatformdefs (which sets _GNU_SOURCE and
** __GLIBC__ through a stub).  Qt is told it is a generic Unix by -U__linux__ and
** -D__toaru__ (see qt5-toaru/patches/qsystemdetection.toaru.patch).
**
****************************************************************************/

#ifndef QPLATFORMDEFS_H
#define QPLATFORMDEFS_H

// Get Qt defines/settings

#include "qglobal.h"

#include <unistd.h>

#include <pthread.h>
#include <dirent.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <signal.h>
#include <dlfcn.h>

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/ipc.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <netinet/in.h>

/* ToaruOS has no net/if.h worth using */
#ifndef QT_NO_IPV6IFNAME
#  define QT_NO_IPV6IFNAME
#endif

/* ToaruOS stdio has fseek/ftell but not fseeko/ftello */
#ifndef QT_NO_USE_FSEEKO
#  define QT_NO_USE_FSEEKO
#endif

#include "../common/posix/qplatformdefs.h"

#define QT_SOCKLEN_T        socklen_t

#define QT_SNPRINTF         ::snprintf
#define QT_VSNPRINTF        ::vsnprintf

#undef QT_OPEN_LARGEFILE
#define QT_OPEN_LARGEFILE   0

#endif // QPLATFORMDEFS_H
