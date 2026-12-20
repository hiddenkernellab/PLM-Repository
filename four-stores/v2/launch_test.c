// Test the real server startup path with local, synchronous console doubles.
#define HKL_LOCAL_ROOT
#define HKL_WEB_LOG "startup.log"
#define main stores_main
#include "main.c"
#undef main
#include <assert.h>
int sceKernelSendNotificationRequest(int d,WebNotice *n,size_t size,int flags) {
    (void)d;(void)n;(void)size;(void)flags;return 0;
}
int sceNetCtlInit(void){return 0;}
static void check(const char *request,const char *expected) {
    int fd=socket(AF_INET,SOCK_STREAM,0);
    assert(fd>=0);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(8846),.sin_addr.s_addr=htonl(0x7f000001)};
    assert(!connect(fd,(struct sockaddr*)&a,sizeof a));
    char msg[512];
    int n=snprintf(msg,sizeof msg,"%s HTTP/1.1\r\nHost: 127.0.0.1:8846\r\nOrigin: http://127.0.0.1:8846\r\nX-HKL-Menu: 1\r\nContent-Length: 0\r\n\r\n",request);
    assert(send_bytes(fd,msg,n));
    char data[8192]={0};size_t len=0;
    while(len<sizeof data-1) {
        ssize_t got=recv(fd,data+len,sizeof data-1-len,0);
        if(got<=0) break;
        len+=got;
    }
    assert(strstr(data,expected));
    while(recv(fd,msg,sizeof msg,0)>0){}
    close(fd);
}
int sceSystemServiceLaunchWebBrowser(const char *url) {
    assert(!strcmp(url,"http://127.0.0.1:8846/"));
    check("GET /","HTTP/1.1 200");
    check("POST /key/0","\"rows\":[");
    check("POST /key/8192","\"closed\":true");
    return 0;
}
int main(void) {
    alarm(6);
    int rc=stores_main();
    assert(rc==0);
    puts("PASS synchronous launch, menu state, close");
    return rc;
}
