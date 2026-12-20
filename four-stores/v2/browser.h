// SPDX-License-Identifier: GPL-3.0-or-later
// PLM-style console browser launch. Only the local console can reach this UI.
// No arbitrary file paths, URLs or shell commands are accepted.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <poll.h>
#include <signal.h>
#include <strings.h>
#include "browser_page.h"
static char state_json[65536],authority[48];
static size_t used;
static void emit(const char *fmt,...) {
    if(used>=sizeof state_json) return;
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(state_json+used,sizeof state_json-used,fmt,ap);
    va_end(ap);
    used=n<0?sizeof state_json:used+(size_t)n;
}
static void quoted(const char *p) {
    emit("\"");
    for(;*p;p++) {
        unsigned char c=(unsigned char)*p;
        if(c<32 || c=='"' || c=='\\') emit("\\u%04x",c);
        else emit("%c",c);
    }
    emit("\"");
}
static int json_state(void) {
    used=0;
    emit("{\"cursor\":%d,\"mode\":%d,\"grid\":%d,\"message\":",cursor,mode,grid);
    quoted(message);emit(",\"latest\":");quoted(latest);emit(",\"rows\":[");
    for(int i=0;i<COUNT;i++) {
        Row *s=rows+i;
        char path[2120];
        snprintf(path,sizeof path,"%s%s%s",s->copies>0?s->path:s->history->app.repository,
                 s->copies>1?" + ":"",s->second);
        emit("%s{\"name\":",i?",":"");quoted(s->history->app.name);
        emit(",\"id\":");quoted(s->history->app.title_id);
        emit(",\"tag\":");quoted(s->history->tag);
        emit(",\"path\":");quoted(path);
        emit(",\"status\":");quoted(status(s));
        emit(",\"local\":");quoted(s->version>=0?s->history[s->version].tag:status(s));
        emit(",\"marked\":%d,\"allowed\":[%d,%d,%d]}",s->marked,
             online&&plan(s,INSTALL)>0,online&&plan(s,UPDATE)>0,plan(s,REMOVE)>0);
    }
    emit("]}");
    return used<sizeof state_json;
}
static int send_bytes(int fd,const char *p,size_t n) {
    while(n) {
#ifdef MSG_NOSIGNAL
        ssize_t sent=send(fd,p,n,MSG_NOSIGNAL);
#else
        ssize_t sent=send(fd,p,n,0);
#endif
        if(sent<0 && errno==EINTR) continue;
        if(sent<=0) return 0;
        p+=sent;n-=(size_t)sent;
    }
    return 1;
}
static int respond(int fd,int code,const char *mime,const char *body,size_t n) {
    char h[640];
    int len=snprintf(h,sizeof h,"HTTP/1.1 %d %s\r\nConnection: close\r\nCache-Control: no-store\r\n"
      "Content-Type: %s; charset=utf-8\r\nContent-Length: %zu\r\nX-Frame-Options: DENY\r\n"
      "X-Content-Type-Options: nosniff\r\nContent-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; "
      "style-src 'unsafe-inline'; img-src data:; connect-src 'self'; frame-ancestors 'none'\r\n\r\n",
      code,code==200?"OK":"Forbidden",mime,n);
    return len>0 && len<(int)sizeof h && send_bytes(fd,h,(size_t)len) && send_bytes(fd,body,n);
}
static int control(unsigned k) {
    if(k>=100 && k<100+COUNT){cursor=(int)k-100;latest[0]=0;return 0;}
    if(k>=200 && k<=202){mode=(int)k-200;return 0;}
    switch(k) {
    case 0:return 0;
    case OPTIONS:case TRI:case L1:case R1:case SQUARE:
    case UP:case LEFT:case DOWN:case RIGHT:case CIRCLE:case L2:case R2:case CROSS:break;
    default:return -1;
    }
    // Browser sends CROSS only after its explicit modal confirmation.
    int result=input(k);
    if(k==CROSS && confirm) result=input(CROSS);
    return result;
}
// 0 invalid or static page, 1 active UI, 2 explicit exit
static int request_menu(int fd,int already_open) {
    char buf[8192],origin[80];size_t n=0;
    struct timeval t={2,0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
#ifdef SO_NOSIGPIPE
    int one=1;setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one);
#endif
    while(n<sizeof buf-1) {
        ssize_t got=recv(fd,buf+n,sizeof buf-1-n,0);
        if(got<=0 || memchr(buf+n,0,(size_t)got)) return 0;
        n+=(size_t)got;buf[n]=0;
        if(strstr(buf,"\r\n\r\n")) break;
    }
    if(!strstr(buf,"\r\n\r\n")) return 0;
    char *end=strstr(buf,"\r\n");*end=0;
    int host=0,local=0,custom=0;
    snprintf(origin,sizeof origin,"http://%s",authority);
    for(char *p=end+2;*p && *p!='\r';p=end+2) {
        end=strstr(p,"\r\n");if(!end) return 0;
        *end=0;
        if(!strncasecmp(p,"Host: ",6)) {if(host++ || strcmp(p+6,authority)) goto reject;}
        if(!strncasecmp(p,"Origin: ",8)) {if(local++ || strcmp(p+8,origin)) goto reject;}
        if(!strcasecmp(p,"X-HKL-Menu: 1")) custom++;
    }
    if(host!=1) goto reject;
    if(!strcmp(buf,"GET / HTTP/1.1")) {
        respond(fd,200,"text/html",menu_page,sizeof menu_page-1);
        return 0;
    }
    if(custom!=1 || local!=1 || strncmp(buf,"POST /key/",10)) goto reject;
    char *tail=NULL;
    unsigned long k=strtoul(buf+10,&tail,10);
    if(tail==buf+10 || k>32768 || strcmp(tail," HTTP/1.1") || (!already_open && k)) goto reject;
    if(!already_open) {
        cursor=12;online=net_init()==0;
        refresh();
        strcpy(message,online?"Solo se aplicarán las acciones confirmadas.":"Red no disponible. Descargas desactivadas.");
    }
    int result=control((unsigned)k);
    if(result<0) goto reject;
    if(result) {
        static const char closed[]="{\"closed\":true}";
        respond(fd,200,"application/json",closed,sizeof closed-1);
        return 2;
    }
    if(json_state())respond(fd,200,"application/json",state_json,used);
    else respond(fd,500,"text/plain","",0);
    return 1;
reject:
    respond(fd,403,"text/plain","",0);
    return 0;
}
#ifndef HKL_BROWSER_TEST
extern int sceSystemServiceLaunchWebBrowser(const char *);
extern int sceNetCtlInit(void);
#include <pthread.h>
/* The system browser may wait for HTTP before returning. Keep the accept
 * loop independent. Only authority (already initialized) is shared. */
static void *open_local_menu(void *arg) {
    web_trace("browser launch begin",0,0);
    int rc=sceSystemServiceLaunchWebBrowser((const char *)arg);
    web_trace("browser launch returned",rc,0);
    if(rc) web_notice("HiddenKernel Stores | Abre http://127.0.0.1:8846/ en la consola");
    return NULL;
}
#endif
static int browser_menu(void) {
    int server=socket(AF_INET,SOCK_STREAM,0);
    if(server<0) {
#ifndef HKL_BROWSER_TEST
        web_trace("socket",errno,0);
        web_notice("HiddenKernel Stores | Error al crear el servidor local");
#endif
        return 0;
    }
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(UINT32_C(0x7f000001))  /* 127.0.0.1 only, including SDKs without INADDR_LOOPBACK */;
    #ifndef HKL_BROWSER_TEST
    addr.sin_port=htons(8846);
    #endif
    socklen_t len=sizeof addr;
    int active=0;
    int reuse=1;
    setsockopt(server,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
    if(bind(server,(struct sockaddr*)&addr,len) || listen(server,4) ||
       getsockname(server,(struct sockaddr*)&addr,&len)) {
#ifndef HKL_BROWSER_TEST
        web_trace("bind/listen",errno,0);
        web_notice("HiddenKernel Stores | Puerto local 8846 no disponible");
#endif
        goto done;
    }
    snprintf(authority,sizeof authority,"127.0.0.1:%u",(unsigned)ntohs(addr.sin_port));
    char url[80];snprintf(url,sizeof url,"http://%s/",authority);
#ifdef HKL_BROWSER_TEST
    puts(url);fflush(stdout);
#else
    web_trace("HTTP listening on 127.0.0.1:8846",0,0);
    web_notice("HiddenKernel Stores 2.0.6-dev | http://127.0.0.1:8846/");
    pthread_t opener;
    int launch_rc=pthread_create(&opener,NULL,open_local_menu,url);
    web_trace("browser thread",launch_rc,0);
    if(launch_rc) web_notice("HiddenKernel Stores | Abre http://127.0.0.1:8846/ en la consola");
    /* This diagnostic build does not register or change a Multimedia icon. */
    int first_request=1;
#endif
#ifdef HKL_BROWSER_TEST
    time_t expiry=time(NULL)+18;
    while(time(NULL)<expiry) {
#else
    /* Keep local service available even if automatic browser launch fails. */
    for(;;) {
#endif
        struct pollfd waitfd={server,POLLIN,0};
        int rc=poll(&waitfd,1,1000);
        if(rc<0 && errno==EINTR)continue;
        if(rc<0 || (rc>0 && !(waitfd.revents&POLLIN)))break;
        if(!rc)continue;
        int fd=accept(server,NULL,NULL);
        if(fd<0)continue;
#ifndef HKL_BROWSER_TEST
        if(first_request){web_trace("HTTP first connection",0,0);first_request=0;}
#endif
        int state=request_menu(fd,active);
#ifndef HKL_BROWSER_TEST
        if(!active && state==1) web_trace("menu initialized",0,0);
#endif
        close(fd);
        if(state==2)break;
        if(state==1){active=1;
#ifdef HKL_BROWSER_TEST
            expiry=time(NULL)+600;
#endif
        }
    }
    close(server);
#ifndef HKL_BROWSER_TEST
    /* Do not unload the application while the browser call is running. */
    if(!launch_rc) pthread_join(opener,NULL);
#endif
    if(active && online)net_close();
    return active;
done:
    close(server);
    return 0;
}
