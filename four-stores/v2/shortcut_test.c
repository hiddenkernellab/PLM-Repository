// SPDX-License-Identifier: GPL-3.0-or-later
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#define HKL_SHORTCUT_ROOT "apps"
#include "shortcut.h"
static int init_error,install_error,calls;
int sceAppInstUtilInitialize(void){return init_error;}
int sceAppInstUtilAppInstallTitleDir(const char *id,const char *root,void *arg){
    assert(!strcmp(id,HKL_SHORTCUT_ID)&&!strcmp(root,HKL_SHORTCUT_ROOT)&&!arg);
    calls++;return install_error;
}
int main(void){
    assert(register_shortcut()==EACCES);
    assert(!mkdir("apps",0755));
    init_error=123;assert(register_shortcut()==123&&!calls);init_error=0;
    install_error=456;assert(register_shortcut()==456&&calls==1);
    install_error=0;assert(!register_shortcut()&&calls==2);
    assert(!register_shortcut()&&calls==3);
    const char *p="apps/" HKL_SHORTCUT_ID "/sce_sys/param.json";
    FILE *f=fopen(p,"wb");assert(f);fputs("other",f);fclose(f);
    assert(register_shortcut()==EEXIST&&calls==3);
    f=fopen(p,"rb");assert(f);char b[8]={0};assert(fread(b,1,5,f)==5);fclose(f);assert(!strcmp(b,"other"));
    puts("PASS shortcut registration, retry, missing permission and collision preservation");
    return 0;
}
