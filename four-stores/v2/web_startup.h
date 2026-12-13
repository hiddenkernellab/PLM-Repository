// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HKL_WEB_STARTUP_H
#define HKL_WEB_STARTUP_H
typedef struct { char reserved[45],message[3075]; } WebNotice;
extern int sceKernelSendNotificationRequest(int,WebNotice*,size_t,int);
static void web_trace(const char *stage,int rc,int reset) {
    FILE *f=fopen("/data/hiddenkernel-stores-startup.log",reset?"w":"a");
    if(f){fprintf(f,"%s: 0x%08X\n",stage,(unsigned)rc);fclose(f);}
    fprintf(stderr,"HKL Stores | %s: 0x%08X\n",stage,(unsigned)rc);
    fflush(stderr);
}
static void web_notice(const char *msg){
    WebNotice n={0};
    snprintf(n.message,sizeof n.message,"%s",msg);
    web_trace("notification",sceKernelSendNotificationRequest(0,&n,sizeof n,0),0);
}
#endif
