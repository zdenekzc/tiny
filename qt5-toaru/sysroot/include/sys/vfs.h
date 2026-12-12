#ifndef _SYS_VFS_H
#ifdef __cplusplus
extern "C" {
#endif
#define _SYS_VFS_H
#include <sys/types.h>
struct statfs { long f_type, f_bsize, f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_fsid, f_namelen, f_frsize, f_flags, f_spare [4]; };
extern int statfs (const char *, struct statfs *);
extern int fstatfs (int, struct statfs *);
#endif

#ifdef __cplusplus
}
#endif
