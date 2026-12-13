#define HKL_HOST_TEST
#include "manager.h"
#include <assert.h>
static const char *body="abc";
static void write_data(const char *p,const char *s) {
    FILE *f=fopen(p,"wbx"); assert(f && fputs(s,f)>=0 && !fclose(f));
}
static int download_release(const Release *r,const char *p) {
    (void)r;
    if (!body) return -1;
    write_data(p,body);
    return 0;
}
#define NEW "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
#define OLD "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
#define MOCK(id) {{{id,"local",id,id ".ffpkg"},"v2",NEW},{{0},"v1",OLD},{{0},0,0}}
static const Release a[]=MOCK("A"),b[]=MOCK("B");
int main(void) {
    assert(!mkdir("mnt",0700) && !mkdir("mnt/usb0",0700));
    Row rows[2]={{.history=a},{.history=b}};
    Row *s=rows;
    int bad;
    scan(s);scan(s+1);
    assert(plan(s,INSTALL)==HKL_INSTALL);
    s->marked=1;
    assert(batch(rows,2,INSTALL,0,0,&bad)==1 && !bad && !s[1].copies);
    assert(batch(rows,2,INSTALL,1,0,&bad)==1 && !bad);
    assert(plan(s,UPDATE)==HKL_NOOP && plan(s,INSTALL)==HKL_NOOP);
    puts("PASS install, select, install all, no reinstall");
    write_data("homebrew/settings","abc");
    assert(!unlink(s->path));
    write_data("mnt/usb0/A.ffpkg","");
    scan(s);
    assert(s->version==1 && plan(s,UPDATE)==HKL_UPDATE);
    body="tampered";
    assert(apply(s,UPDATE,0)<0 && valid(s->path,OLD));
    body=NULL;
    assert(apply(s,UPDATE,0)<0 && valid(s->path,OLD));
    body="abc";fail_commit=1;
    assert(apply(s,UPDATE,0)<0 && valid(s->path,OLD));
    fail_commit=0;
    assert(batch(rows,2,UPDATE,1,0,&bad)==1 && !bad && valid("mnt/usb0/A.ffpkg",NEW));
    puts("PASS integrity, network failure, rollback, update all, original volume");
    write_data("homebrew/A.exfat","abc");
    assert(apply(s,REMOVE,1)<0);
    scan(s);assert(s->copies==2 && !strcmp(status(s),DUPE) && plan(s,REMOVE)==HKL_BLOCKED);
    assert(!unlink("homebrew/A.exfat"));
    scan(s);
    s->marked=s[1].marked=1;
    assert(!batch(rows,2,REMOVE,0,0,&bad) && valid(s->path,NEW));
    assert(!batch(rows,2,REMOVE,1,1,&bad));
    assert(batch(rows,2,REMOVE,0,1,&bad)==2 && !bad);
    assert(valid("homebrew/settings",NEW));
    puts("PASS duplicates, stale selection, confirmation, multiple removal, data");
    write_data("homebrew/A.ffpkg","unknown");scan(s);
    assert(!strcmp(status(s),UNKNOWN) && apply(s,REMOVE,1)<0 && apply(s,UPDATE,1)<0);
    assert(!symlink("settings","homebrew/B.ffpkg"));
    scan(s+1);assert(s[1].copies<0 && apply(s+1,INSTALL,0)<0);
    puts("PASS unknown version, unsafe path");
}
