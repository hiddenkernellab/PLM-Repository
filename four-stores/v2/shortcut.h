// SPDX-License-Identifier: GPL-3.0-or-later
// Dedicated local web shortcut. Use the existing application service only.
// Layout reference: owendswang/ps5-web-file-manager (GPL-3.0).
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "launcher_icon.h"
#ifndef HKL_SHORTCUT_ROOT
#define HKL_SHORTCUT_ROOT "/user/app"
#endif
#define HKL_SHORTCUT_ID "HKST88460"
extern int sceAppInstUtilInitialize(void);
extern int sceAppInstUtilAppInstallTitleDir(const char *,const char *,void *);
static const char shortcut_param[] =
    "{\"applicationCategoryType\":65536,\"titleId\":\"" HKL_SHORTCUT_ID
    "\",\"deeplinkUri\":\"http://127.0.0.1:8846/\","
    "\"localizedParameters\":{\"defaultLanguage\":\"en-US\","
    "\"en-US\":{\"titleName\":\"HiddenKernel Stores\"},"
    "\"es-ES\":{\"titleName\":\"HiddenKernel Stores\"}}}\n";
static int own_directory(const char *path) {
    struct stat s;
    return lstat(path,&s)==0 && S_ISDIR(s.st_mode);
}
static int same_asset(const char *path,const void *bytes,size_t n) {
    struct stat s;
    if(lstat(path,&s)||!S_ISREG(s.st_mode)||s.st_size<0||(size_t)s.st_size!=n)return 0;
    int fd=open(path,O_RDONLY|O_NOFOLLOW);
    if(fd<0)return 0;
    unsigned char b[4096];size_t pos=0;
    while(pos<n){
        size_t count=n-pos<sizeof b?n-pos:sizeof b;
        ssize_t got=read(fd,b,count);
        if(got<0&&errno==EINTR)continue;
        if(got<=0||memcmp(b,(const unsigned char*)bytes+pos,(size_t)got)){close(fd);return 0;}
        pos+=(size_t)got;
    }
    close(fd);return 1;
}
static int new_asset(const char *path,const void *bytes,size_t n) {
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0644);
    if(fd<0)return -1;
    size_t pos=0;int err=0;
    while(pos<n){
        ssize_t written=write(fd,(const char*)bytes+pos,n-pos);
        if(written<0&&errno==EINTR)continue;
        if(written<=0){err=errno?errno:EIO;break;}
        pos+=(size_t)written;
    }
    if(close(fd)&&!err)err=errno;
    if(err){unlink(path);errno=err;return -1;}
    return 0;
}
static int register_shortcut(void) {
    const char *root=HKL_SHORTCUT_ROOT;
    const char *base=HKL_SHORTCUT_ROOT "/" HKL_SHORTCUT_ID;
    const char *sys=HKL_SHORTCUT_ROOT "/" HKL_SHORTCUT_ID "/sce_sys";
    const char *param=HKL_SHORTCUT_ROOT "/" HKL_SHORTCUT_ID "/sce_sys/param.json";
    const char *icon=HKL_SHORTCUT_ROOT "/" HKL_SHORTCUT_ID "/sce_sys/icon0.png";
    if(!own_directory(root))return EACCES;
    int rc=sceAppInstUtilInitialize();
    if(rc)return rc;
    if(mkdir(base,0755)){
        if(errno!=EEXIST)return errno;
        // Never overwrite unknown or conflicting application files.
        if(!own_directory(base)||!own_directory(sys)||
           !same_asset(param,shortcut_param,sizeof shortcut_param-1)||
           !same_asset(icon,hkl_launcher_icon,hkl_launcher_icon_len))return EEXIST;
    }else{
        if(mkdir(sys,0755)){rc=errno;rmdir(base);return rc;}
        if(new_asset(param,shortcut_param,sizeof shortcut_param-1)){rc=errno;rmdir(sys);rmdir(base);return rc;}
        if(new_asset(icon,hkl_launcher_icon,hkl_launcher_icon_len)){
            rc=errno;unlink(param);rmdir(sys);rmdir(base);return rc;
        }
    }
    // Register just our own title, not all apps. No fallback that changes privileges.
    return sceAppInstUtilAppInstallTitleDir(HKL_SHORTCUT_ID,root,NULL);
}
