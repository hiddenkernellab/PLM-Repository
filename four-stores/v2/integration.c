// Exercise production HTTPS, policy and transactions in an isolated test directory.
#define HKL_LOCAL_ROOT
#include "manager.h"
#include "inventory.h"
#include <assert.h>
int main(void) {
    assert(!net_init() && !mkdir("mnt",0700) && !mkdir("mnt/usb0",0700));
    Row *s=rows+12;
    scan(s);
    int bad=0;
    assert(plan(s,INSTALL)==HKL_INSTALL && batch(s,1,INSTALL,1,0,&bad)==1 && !bad);
    puts(status(s));
    assert(s->version==0 && plan(s,INSTALL)==HKL_NOOP && plan(s,UPDATE)==HKL_NOOP);
    puts("PASS official EmuStore v0.4.0 install, 19 files, no reinstall");
    assert(apply(s,REMOVE,0)<0 && apply(s,REMOVE,1)==0 && !s->copies);
    assert(!mkdir("mnt/usb0/homebrew",0700));
    assert(!rename("PPSA97631","mnt/usb0/homebrew/PPSA97631"));
    scan(s);
    assert(s->version==1 && plan(s,UPDATE)==HKL_UPDATE);
    assert(!apply(s,UPDATE,0) && s->version==0);
    assert(!strcmp(s->path,"mnt/usb0/homebrew/PPSA97631"));
    puts("PASS official EmuStore v0.3.1 to v0.4.0 on simulated USB");
    assert(!apply(s,REMOVE,1) && !s->copies);
    net_close();
}
