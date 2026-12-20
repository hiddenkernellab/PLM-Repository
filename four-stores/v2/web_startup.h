// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HKL_WEB_STARTUP_H
#define HKL_WEB_STARTUP_H
typedef struct { char reserved[45],message[3075]; } WebNotice;
extern int sceKernelSendNotificationRequest(int,WebNotice*,size_t,int);
#ifndef HKL_WEB_LOG
#define HKL_WEB_LOG "/data/hiddenkernel-stores-startup.log"
#endif
static void web_trace(const char *stage,int rc,int reset) {
    FILE *f=fopen(HKL_WEB_LOG,reset?"w":"a");
    if(f){fprintf(f,"%s: 0x%08X\n",stage,(unsigned)rc);fclose(f);}
}
/* No stdio or allocation before the first visible sign of life. */
static void web_begin(void) {
    static WebNotice first={.message="HiddenKernel Stores 2.0.6-dev | Iniciando servidor web"};
    int rc=sceKernelSendNotificationRequest(0,&first,sizeof first,0);
    web_trace("main entered 2.0.6-dev",0,1);
    web_trace("notification",rc,0);
}
static void web_notice(const char *msg){
    WebNotice n={0};
    snprintf(n.message,sizeof n.message,"%s",msg);
    web_trace("notification",sceKernelSendNotificationRequest(0,&n,sizeof n,0),0);
}
#endif
