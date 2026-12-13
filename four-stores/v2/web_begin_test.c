#include <assert.h>
#include <stdio.h>
#include <string.h>
#define HKL_WEB_LOG "web-begin.log"
#include "web_startup.h"
static int calls, result;
int sceKernelSendNotificationRequest(int d,WebNotice *n,size_t size,int flags) {
    assert(!d && !flags && size==sizeof *n);
    if(!calls++) {
        assert(strstr(n->message,"Iniciando servidor web"));
        assert(!fopen(HKL_WEB_LOG,"r"));
    }
    return result;
}
int main(void) {
    for(result=0;result>=-1;result--) {
        calls=0;
        web_begin();
        web_notice("test");
        assert(calls==2);
        FILE *f=fopen(HKL_WEB_LOG,"r");
        assert(f);
        char buf[512]={0};
        assert(fread(buf,1,sizeof buf-1,f)>0);
        fclose(f);
        assert(strstr(buf,"main entered"));
        assert(strstr(buf,result?"notification: 0xFFFFFFFF":"notification: 0x00000000"));
        assert(!remove(HKL_WEB_LOG));
    }
    return 0;
}
