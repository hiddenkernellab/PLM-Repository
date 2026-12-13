// SPDX-License-Identifier: GPL-3.0-or-later
#include <stddef.h>
#include <fcntl.h>
#include <unistd.h>
typedef struct { char reserved[45], message[3075]; } Notice;
static Notice notice={.message="HiddenKernel | PRUEBA DE ARRANQUE OK"};
#ifndef HKL_BOOT_LOG
#define HKL_BOOT_LOG "/data/hiddenkernel-boot-test.log"
#endif
#ifdef HKL_HOST_TEST
static int sceKernelSendNotificationRequest(int d,Notice *n,size_t size,int flags) {
    (void)d;(void)n;(void)size;(void)flags;return 0;
}
#else
extern int sceKernelSendNotificationRequest(int,Notice*,size_t,int);
#endif
int main(void) {
    static const char entered[]="HKL_BOOT_TEST 1.0.0: main entered\n";
    static const char ok[]="Notification returned success\n";
    static const char bad[]="Notification returned error\n";
    (void)write(STDOUT_FILENO,entered,sizeof entered-1);
    int fd=open(HKL_BOOT_LOG,O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(fd>=0)(void)write(fd,entered,sizeof entered-1);
    int rc=sceKernelSendNotificationRequest(0,&notice,sizeof notice,0);
    if(fd>=0){
        if(rc==0)(void)write(fd,ok,sizeof ok-1);
        else (void)write(fd,bad,sizeof bad-1);
        close(fd);
    }
    return rc!=0;
}
