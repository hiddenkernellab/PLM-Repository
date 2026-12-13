// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager.h"
#include "ui.h"
static const Release wings[]={
    {{"Wings","LaRazaDelSol/wings-app","PPSA99178","PPSA99178.ffpkg"},"v0.1.3","32f898959d70c62a06a294249b5af0681fc4d039722b2d7d0521d706aab1503d"},
    {{"Wings","LaRazaDelSol/wings-app","PPSA99178","PPSA99178.ffpkg"},"v0.1.2","99b90add3628a6466510ddf0c646c331fcb6be50fde83332c34b1ab7d9168e49"},
    {{"Wings","LaRazaDelSol/wings-app","PPSA99178","PPSA99178.ffpkg"},"v0.1.1","ce2945c7f4c8eaa208a1138827c4e8782588e4acaeaae45acc4c85a5c4131e45"},
    {{"Wings","LaRazaDelSol/wings-app","PPSA99178","PPSA99178.ffpkg"},"v0.1.0","7597dc7c53f4174302af89aafa1d049745564c0b8f76433b6fade88e4a05105d"},
    {{0},0,0}
};
static Row rows[]={{.history=wings}};
#define COUNT ((int)(sizeof rows/sizeof rows[0]))
enum {OPTIONS=8,UP=16,RIGHT=32,DOWN=64,LEFT=128,L2=256,R2=512,L1=1024,R1=2048,
      TRI=4096,CIRCLE=8192,CROSS=16384,SQUARE=32768};
static void refresh(void) {
    for(int i=0;i<COUNT;i++) {scan(rows+i);rows[i].marked=0;}
}
static int input(unsigned key) {
    int all=0,accepted=0;
    if(confirm) {
        if(key==CIRCLE) {confirm=0;return 0;}
        if(key!=CROSS) return 0;
        accepted=1; confirm=0;
    } else {
        int step=grid?4:1;
        switch(key) {
          case CIRCLE:return 1;
          case OPTIONS:refresh();strcpy(message,"Lectura completada.");return 0;
          case TRI:grid=!grid;return 0;
          case RIGHT:if(cursor+1<COUNT) cursor++;return 0;
          case LEFT:if(cursor) cursor--;return 0;
          case UP:if(cursor>=step) cursor-=step;return 0;
          case DOWN:if(cursor+step<COUNT) cursor+=step;return 0;
          case L1:mode=(mode+2)%3;return 0;
          case R1:mode=(mode+1)%3;return 0;
          case SQUARE:rows[cursor].marked^=1;return 0;
          case L2:mode=INSTALL;all=1;break;
          case R2:mode=UPDATE;all=1;break;
          case CROSS:break;
          default:return 0;
        }
    }
    int marked=0,eligible=0,bad=0;
    for(int i=0;i<COUNT;i++) marked+=rows[i].marked;
    Row *list=all||marked?rows:rows+cursor;
    int n=all||marked?COUNT:1;
    for(int i=0;i<n;i++)
        if((all||!marked||list[i].marked) && plan(list+i,mode)>0) eligible++;
    if(!eligible) {
        strcpy(message,"Sin cambios aplicables. Comprueba el estado y la acción elegida.");
        return 0;
    }
    if(mode==REMOVE && !accepted) {confirm=eligible;return 0;}
    if(!all && !marked) list->marked=1;
    int ok=batch(list,n,mode,all,accepted,&bad);
    if(!all && !marked) list->marked=0;
    snprintf(message,sizeof message,"%s    Completadas %d    Fallos %d%s",actions[mode],ok,bad,
        bad?"    Comprueba conexión, permisos, espacio y copias.":"");
    return 0;
}
#ifdef PREVIEW
#include <assert.h>
static void snapshot(const char *file) {
    draw(rows,COUNT);
    FILE *f=fopen(file,"wb"); assert(f);
    fwrite(pixels,4,1920*1080,f);fclose(f);
}
int main(void) {
    assert(!net_init());
    pixels=calloc(1920*1080,4);
    snapshot("grid.raw");input(TRI);snapshot("list.raw");
    input(SQUARE);assert(rows[0].marked);
    input(R1);input(R1);rows[0].copies=1;rows[0].version=0;
    input(CROSS);assert(confirm);input(CIRCLE);assert(!confirm && rows[0].copies);
    free(pixels);net_close();
}
#else
// VideoOut ABI and buffer layout adapted from BlackBearReloaded (GPL-3.0-or-later).
extern int sceUserServiceInitialize(void*),sceUserServiceGetInitialUser(int*);
extern int scePadInit(void),scePadOpen(int,int,int,void*),scePadReadState(int,void*),scePadClose(int);
extern int sceVideoOutOpen(int,int,int,void*),sceVideoOutClose(int),sceVideoOutWaitVblank(int);
extern int sceVideoOutSubmitFlip(int,int,unsigned,int64_t);
extern void sceVideoOutSetBufferAttribute2(void*,uint64_t,unsigned,unsigned,unsigned,uint64_t,unsigned,uint64_t);
extern int sceVideoOutRegisterBuffers2(int,int,int,void*,int,void*,int,void*);
extern size_t sceKernelGetDirectMemorySize(void);
extern int sceKernelAllocateDirectMemory(int64_t,int64_t,size_t,size_t,int,int64_t*);
extern int sceKernelMapDirectMemory(void**,size_t,int,int,int64_t,size_t);
extern int sceKernelReleaseDirectMemory(int64_t,size_t),sceKernelMunmap(void*,size_t);
#define FRAME 0x1000000
static int run(int pad,int video,void *mem) {
    uint64_t attr[10]={0};
    void *buffers[2][4]={{mem},{(char*)mem+FRAME}};
    sceVideoOutSetBufferAttribute2(attr,UINT64_C(0x8000000022000000),0,1920,1080,0,0,0);
    if(sceVideoOutRegisterBuffers2(video,0,0,buffers,2,attr,0,NULL)<0) return 1;
    unsigned held=~0u;
    int dirty=1,back=0,errors=0;
    for(;;) {
        if(dirty) {
            pixels=buffers[back][0];
            draw(rows,COUNT);
            __asm__ volatile("sfence":::"memory");
            if(sceVideoOutSubmitFlip(video,back,1,0)<0) return 1;
            back^=1; dirty=0;
            if(sceVideoOutWaitVblank(video)<0) return 1;
        }
        if(sceVideoOutWaitVblank(video)<0) return 1;
        uint32_t data[128]={0};
        if(scePadReadState(pad,data)<0 || !data[19]) {
            held=~0u;if(++errors>600) return 1;continue;
        }
        errors=0;
        unsigned key=data[0]&~held;held=data[0];
        if(!key) continue;
        if(input(key)) return 0;
        dirty=1;
    }
}
int main(void) {
    int user=0,rc=1;
    sceUserServiceInitialize(NULL);
    if(sceUserServiceGetInitialUser(&user)<0 || scePadInit()<0) return 1;
    int pad=scePadOpen(user,0,0,NULL);
    if(pad<0) return 1;
    int video=sceVideoOutOpen(255,0,0,NULL);
    if(video<0) {scePadClose(pad);return 1;}
    int64_t phys=0;void *mem=NULL;
    if(sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),2*FRAME,0x200000,3,&phys)>=0) {
        if(sceKernelMapDirectMemory(&mem,2*FRAME,0x33,0,phys,0x200000)>=0) {
            refresh();
            if(!net_init()) {rc=run(pad,video,mem);net_close();}
            sceVideoOutClose(video);
            sceKernelMunmap(mem,2*FRAME);
        } else sceVideoOutClose(video);
        sceKernelReleaseDirectMemory(phys,2*FRAME);
    } else sceVideoOutClose(video);
    scePadClose(pad);
    return rc;
}
#endif
