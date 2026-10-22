#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "fs_nx.h"

int __real_rename(const char *from,const char *to);
static int fail_install;
int __wrap_rename(const char *from,const char *to)
{
    struct stat st;
    /* Model HOS: unlike POSIX, rename cannot overwrite a file. */
    if (stat(to,&st)==0) { errno=EEXIST; return -1; }
    if (fail_install && strstr(from,".tmp")) { errno=EACCES; return -1; }
    return __real_rename(from,to);
}
static void write_text(const char *path,const char *text)
{
    FILE *f=fopen(path,"wb"); assert(f);
    assert(fwrite(text,1,strlen(text),f)==strlen(text)); assert(fclose(f)==0);
}
static void expect(const char *path,const char *text)
{
    char actual[80]={0}; FILE *f=ico_nx_fopen_recover(path,"rb"); assert(f);
    assert(fread(actual,1,sizeof(actual)-1,f)==strlen(text)); fclose(f);
    assert(strcmp(actual,text)==0);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    char tmp[4096],path[4096],backup[4110];
    snprintf(tmp,sizeof(tmp),"%s/nx-save-test.tmp",argv[1]);
    snprintf(path,sizeof(path),"%s/nx-save-test.toml",argv[1]);
    snprintf(backup,sizeof(backup),"%s.nx-backup",path);
    remove(tmp); remove(path); remove(backup);
    write_text(tmp,"first"); assert(ico_nx_rename_replace(tmp,path)==0); expect(path,"first");
    write_text(tmp,"second"); assert(ico_nx_rename_replace(tmp,path)==0); expect(path,"second");
    assert(ico_nx_rename_replace(tmp,path)==-1); expect(path,"second");
    write_text(tmp,"third"); fail_install=1;
    assert(ico_nx_rename_replace(tmp,path)==-1); expect(path,"second");
    fail_install=0;
    /* A cut after old->backup: a read recovers the last committed file. */
    assert(__real_rename(path,backup)==0); expect(path,"second");
    assert(ico_nx_rename_replace(tmp,path)==0); expect(path,"third");
    remove(path); remove(backup); remove(tmp);
    puts("nx_fs: first save, repeated replacement, missing source, rollback and recovery passed");
    return 0;
}
