// SPDX-License-Identifier: GPL-3.0-or-later
// Same notification layout as Stores 1.4.
typedef struct { char reserved[45],message[3075]; } Notice;
extern int sceKernelSendNotificationRequest(int,Notice*,size_t,int);
#ifndef HKL_STARTUP_LOG
#define HKL_STARTUP_LOG "/data/hiddenkernel-stores-startup.log"
#endif
static void trace_startup(const char *stage,int rc,int reset) {
    FILE *f=fopen(HKL_STARTUP_LOG,reset?"w":"a");
    if(f) {fprintf(f,"%s: 0x%08X\n",stage,(unsigned)rc);fclose(f);}
    fprintf(stderr,"HKL Stores | %s: 0x%08X\n",stage,(unsigned)rc);
    fflush(stderr);
}
static void notify_startup(Notice *n) {
    int rc=sceKernelSendNotificationRequest(0,n,sizeof *n,0);
    trace_startup("notification",rc,0);
}
static int report(const char *stage,int code) {
    trace_startup(stage,code,0);
    Notice n={0};
    snprintf(n.message,sizeof n.message,"HiddenKernel Stores 2.0.2-dev | %s (0x%08X)",stage,(unsigned)code);
    notify_startup(&n);
    return 1;
}
static int present(int video,int index,void *buffer) {
    pixels=buffer;
    draw(rows,COUNT);
    __asm__ volatile("sfence":::"memory");
    int rc=sceVideoOutSubmitFlip(video,index,1,0);
    if(rc<0) return report("V03 Mostrar imagen",rc);
    rc=sceVideoOutWaitVblank(video);
    return rc<0?report("V04 Sincronizar pantalla",rc):0;
}
static int session_menu(int video,void *mem) {
    uint64_t attr[10]={0};
    void *buffers[2][4]={{mem},{(char*)mem+FRAME}};
    sceVideoOutSetBufferAttribute2(attr,UINT64_C(0x8000000022000000),0,1920,1080,0,0,0);
    int rc=sceVideoOutRegisterBuffers2(video,0,0,buffers,2,attr,0,NULL);
    if(rc<0) return report("V02 Registrar pantalla",rc);
    trace_startup("V02 register OK",rc,0);
    cursor=0;
    for(int i=0;i<COUNT;i++) {rows[i].copies=-1;rows[i].version=-1;}
    strcpy(message,"Iniciando mando y revisando almacenamiento...");
    if(present(video,0,buffers[0][0])) return 1;
    trace_startup("V03 first frame submitted and synchronized",0,0);

    int user=0,priority=256;
    int init=sceUserServiceInitialize(&priority);
    trace_startup("U01 user init",init,0);
    rc=sceUserServiceGetInitialUser(&user);
    if(rc<0) return report(init<0?"U01 Servicio de usuario":"U02 Usuario activo",init<0?init:rc);
    rc=scePadInit();
    int pad=scePadOpen(user,0,0,NULL);
    if(pad<0) return report(rc<0?"P01 Iniciar mando":"P02 Abrir mando",rc<0?rc:pad);
    trace_startup("P02 pad open",pad,0);
    rc=sceNetCtlInit();
    trace_startup("network service",rc,0);
    online=net_init()==0;
    trace_startup("network available",online,0);
    trace_startup("inventory begin",0,0);
    refresh();
    trace_startup("inventory complete",0,0);
    strcpy(message,online?"Menú listo. Selecciona la acción con L1 o R1.":"Red no disponible. Descargas desactivadas.");
    int dirty=1,back=1,errors=0,result=1;
    unsigned held=~0u;
    for(;;) {
        if(dirty) {
            if(present(video,back,buffers[back][0])) break;
            back^=1;dirty=0;
        }
        rc=sceVideoOutWaitVblank(video);
        if(rc<0) {report("V04 Sincronizar pantalla",rc);break;}
        uint32_t data[128]={0};
        rc=scePadReadState(pad,data);
        if(rc<0 || !data[19]) {
            held=~0u;
            if(++errors>600) {report("P03 Mando sin respuesta",rc);break;}
            continue;
        }
        errors=0;
        unsigned key=data[0]&~held;held=data[0];
        if(!key) continue;
        if(input(key)) {result=0;break;}
        dirty=1;
    }
    if(online) net_close();
    scePadClose(pad);
    trace_startup("native session exit",result,0);
    return result;
}
static int native_menu(void) {
    trace_startup("V01 video open begin",0,0);
    int video=sceVideoOutOpen(255,0,0,NULL);
    if(video<0) return report("V01 Abrir pantalla",video);
    trace_startup("V01 video open OK",video,0);
    int64_t phys=0;
    void *mem=NULL;
    int rc=sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),2*FRAME,0x200000,3,&phys);
    if(rc<0) {sceVideoOutClose(video);return report("M01 Reservar memoria",rc);}
    trace_startup("M01 allocation OK",rc,0);
    rc=sceKernelMapDirectMemory(&mem,2*FRAME,0x33,0,phys,0x200000);
    if(rc>=0) trace_startup("M02 mapping OK",rc,0);
    int result=rc<0?report("M02 Mapear memoria",rc):session_menu(video,mem);
    sceVideoOutClose(video);
    pixels=NULL;
    if(rc>=0) sceKernelMunmap(mem,2*FRAME);
    sceKernelReleaseDirectMemory(phys,2*FRAME);
    return result;
}
int main(void) {
    trace_startup("main entered 2.0.2-dev",0,1);
    static Notice start={.message="HiddenKernel Stores 2.0.2-dev | Iniciando pantalla"};
    notify_startup(&start);
    int rc=native_menu();
    if(!rc) return 0;
    trace_startup("native failed; browser fallback",rc,0);
    static Notice fallback={.message="HiddenKernel Stores | Vista nativa no disponible. Probando navegador."};
    notify_startup(&fallback);
    rc=sceNetCtlInit();
    trace_startup("fallback network service",rc,0);
    rc=browser_menu();
    trace_startup("browser session result",rc,0);
    return rc?0:1;
}
