/* HOS rename fails when the destination already exists. Keep a
 * recoverable previous file until the fully flushed replacement is named. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "fs_nx.h"

static int backup_path(char *out, size_t size, const char *path)
{
    int n=snprintf(out,size,"%s.nx-backup",path);
    if (n<0 || (size_t)n>=size) { errno=ENAMETOOLONG; return -1; }
    return 0;
}

int ico_nx_rename_replace(const char *from, const char *to)
{
    if (strcmp(from,to)==0) { return rename(from,to); }
    if (rename(from,to)==0) { return 0; }
    int original=errno;
    struct stat source,target;
    /* Never move the target aside for a missing source or a directory. */
    if (original!=EEXIST || stat(from,&source)!=0 || stat(to,&target)!=0 ||
        !S_ISREG(source.st_mode) || !S_ISREG(target.st_mode)) { errno=original; return -1; }
    char backup[4096];
    if (backup_path(backup,sizeof(backup),to)!=0) { return -1; }
    if (remove(backup)!=0 && errno!=ENOENT) { return -1; }
    if (rename(to,backup)!=0) { return -1; }
    if (rename(from,to)!=0) {
        int failure=errno;
        (void)rename(backup,to);
        errno=failure; return -1;
    }
    (void)remove(backup);
    return 0;
}

FILE *ico_nx_fopen_recover(const char *path, const char *mode)
{
    FILE *f=fopen(path,mode);
    if (f || errno!=ENOENT || mode[0]!='r') { return f; }
    char backup[4096];
    struct stat st;
    if (backup_path(backup,sizeof(backup),path)!=0 || stat(backup,&st)!=0 || !S_ISREG(st.st_mode)) { return NULL; }
    /* A power loss between the two renames left the last good file here. */
    if (rename(backup,path)!=0) { return NULL; }
    return fopen(path,mode);
}
