// SPDX-License-Identifier: GPL-3.0-or-later
// Same notification layout as Stores 1.4.
typedef struct { char reserved[45],message[3075]; } Notice;
extern int sceKernelSendNotificationRequest(int,Notice*,size_t,int);
static int report(const char *stage,int code) {
    Notice n={0};
    snprintf(n.message,sizeof n.message,"HiddenKernel Stores 2.0.1 | %s (0x%08X)",stage,(unsigned)code);
    sceKernelSendNotificationRequest(0,&n,sizeof n,0);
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
static int session_menu(int video,void *mem,int user_init) {
    uint64_t attr[10]={0};
    void *buffers[2][4]={{mem},{(char*)mem+FRAME}};
    sceVideoOutSetBufferAttribute2(attr,UINT64_C(0x8000000022000000),0,1920,1080,0,0,0);
    int rc=sceVideoOutRegisterBuffers2(video,0,0,buffers,2,attr,0,NULL);
    if(rc<0) return report("V02 Registrar pantalla",rc);
    cursor=12;
    for(int i=0;i<COUNT;i++) rows[i].copies=-1;
    strcpy(message,"Iniciando mando y revisando almacenamiento...");
    if(present(video,0,buffers[0][0])) return 1;

    int user=0;
    int init=user_init;
    rc=sceUserServiceGetInitialUser(&user);
    if(rc<0) return report(init<0?"U01 Servicio de usuario":"U02 Usuario activo",init<0?init:rc);
    rc=scePadInit();
    int pad=scePadOpen(user,0,0,NULL);
    if(pad<0) return report(rc<0?"P01 Iniciar mando":"P02 Abrir mando",rc<0?rc:pad);
    online=net_init()==0;
    refresh();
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
    return result;
}
int main(void) {
    static Notice start={.message="HiddenKernel Stores 2.0.1 | Iniciando pantalla"};
    sceKernelSendNotificationRequest(0,&start,sizeof start,0);
    int priority=256;
    sceNetCtlInit();
    int user_init=sceUserServiceInitialize(&priority);
    if(browser_menu()) return 0;
    static Notice fallback={.message="HiddenKernel Stores | Menú local no disponible. Probando vídeo."};
    sceKernelSendNotificationRequest(0,&fallback,sizeof fallback,0);
    int video=sceVideoOutOpen(255,0,0,NULL);
    if(video<0) return report("V01 Abrir pantalla",video);
    int64_t phys=0;
    void *mem=NULL;
    int rc=sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),2*FRAME,0x200000,3,&phys);
    if(rc<0) {sceVideoOutClose(video);return report("M01 Reservar memoria",rc);}
    rc=sceKernelMapDirectMemory(&mem,2*FRAME,0x33,0,phys,0x200000);
    int result=rc<0?report("M02 Mapear memoria",rc):session_menu(video,mem,user_init);
    sceVideoOutClose(video);
    if(rc>=0) sceKernelMunmap(mem,2*FRAME);
    sceKernelReleaseDirectMemory(phys,2*FRAME);
    return result;
}
