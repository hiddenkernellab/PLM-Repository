// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>
#define COUNT 1
#define FRAME 256
static unsigned *pixels;
static int online,cursor;
static struct {int copies;} rows[1];
static char message[160],last[3200];
static int phase,opened,allocated,mapped,control,notices,frames,reads,scans;
static char mem[FRAME*2];
static void draw(void *list,int n){assert(list==rows&&n==1&&pixels);}
static void refresh(void){assert(frames==1);scans++;}
static int input(unsigned key){return key==8192;}
static int net_init(void){return phase==11?-1:0;}
static void net_close(void){assert(online);}
static int sceUserServiceInitialize(void *v){return phase==5?-5:0;}
static int sceUserServiceGetInitialUser(int *u){return phase==5||phase==6?-6:0;}
static int scePadInit(void){return phase==7?-7:0;}
static int scePadOpen(int u,int a,int b,void *p){if(phase==7||phase==8)return -8;return ++control;}
static void scePadClose(int p){control--;}
static int scePadReadState(int p,uint32_t *d){d[19]=1;d[0]=reads++?8192:0;return phase==9?-9:0;}
static int sceVideoOutOpen(int a,int b,int c,void *p){assert(notices==2);if(phase==1)return -1;return ++opened;}
static void sceVideoOutClose(int v){opened--;}
static int sceVideoOutWaitVblank(int v){return phase==10?-10:0;}
static int sceVideoOutSubmitFlip(int v,int i,int mode,int count){frames++;return phase==12?-12:0;}
static void sceVideoOutSetBufferAttribute2(void *a,...){}
static int sceVideoOutRegisterBuffers2(int v,...){return phase==4?-4:0;}
static int sceKernelGetDirectMemorySize(void){return sizeof mem;}
static int sceKernelAllocateDirectMemory(int a,int b,int c,int d,int e,int64_t *p){if(phase==2)return -2;allocated++;return 0;}
static int sceKernelMapDirectMemory(void **p,...){if(phase==3)return -3;mapped++;*p=mem;return 0;}
static void sceKernelMunmap(void *p,int n){mapped--;}
static void sceKernelReleaseDirectMemory(int64_t p,int n){allocated--;}
static int sceNetCtlInit(void){return 0;}
static int browser_menu(void){return 0;}
#define main app_start
#include "startup.h"
#undef main
int sceKernelSendNotificationRequest(int device,Notice *n,size_t size,int flags) {
    assert(size==sizeof *n);
    if(!notices++)assert(strstr(n->message,"Iniciando pantalla"));
    strcpy(last,n->message);
    return 0;
}
int main(void){
    const char *want[]={"","V01","M01","M02","V02","U01","U02","P01","P02","P03","V04","","V03"};
    for(phase=0;phase<13;phase++){
        frames=reads=notices=scans=0;
        int result=app_start();
        assert(!opened&&!allocated&&!mapped&&!control);
        if(*want[phase])assert(result==1&&notices==3&&strstr(last,want[phase]));
        else assert(!result&&frames==2&&scans==1&&online==(phase==0));
    }
    puts("PASS 13 simulated startup paths: initial notification, screen before scan, offline, error codes, cleanup");
}
