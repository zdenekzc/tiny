#ifndef _GRP_H
#define _GRP_H
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
struct group { char * gr_name; char * gr_passwd; gid_t gr_gid; char ** gr_mem; };
struct group * getgrgid (gid_t);
struct group * getgrnam (const char *);
extern int getgrgid_r (gid_t, struct group *, char *, size_t, struct group **);
int getgroups (int, gid_t []);
int setgroups (size_t, const gid_t *);
#ifdef __cplusplus
}
#endif
#endif
