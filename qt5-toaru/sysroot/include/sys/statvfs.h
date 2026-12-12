#ifndef _SYS_STATVFS_H
#define _SYS_STATVFS_H
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
/* ToaruOS compat (Qt 5.6 port): QStorageInfo only; ToaruOS has no statvfs() */
/* Qt keys its statvfs64 selection on QT_LARGEFILE_SUPPORT; ToaruOS off_t is
   already 64-bit, so the 64-bit variant is the ordinary one. */
#define statvfs64 statvfs
#define ST_RDONLY 1
#define ST_NOSUID 2
struct statvfs {
    unsigned long f_bsize;
    unsigned long f_frsize;
    unsigned long f_blocks;
    unsigned long f_bfree;
    unsigned long f_bavail;
    unsigned long f_files;
    unsigned long f_ffree;
    unsigned long f_favail;
    unsigned long f_fsid;
    unsigned long f_flag;
    unsigned long f_namemax;
};
extern int statvfs (const char * path, struct statvfs * buf);
extern int fstatvfs (int fd, struct statvfs * buf);
#ifdef __cplusplus
}
#endif
#endif
