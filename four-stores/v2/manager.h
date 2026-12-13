// SPDX-License-Identifier: GPL-3.0-or-later
#include "legacy.h"
#include <time.h>
#define DUPE "Duplicada"
#define UNKNOWN "Versión desconocida"
typedef struct {
    struct hkl_store_definition app;
    const char *tag, *hash;
} Release;
typedef struct {
    const Release *history; // newest first, terminated by zero
    int copies, version, marked;
    char path[PATH_MAX_LOCAL], second[PATH_MAX_LOCAL];
} Row;

static old_copy locations[MAX_COPIES];
static void scan(Row *s) {
    const struct hkl_store_definition *a=&s->history->app;
    s->path[0]=s->second[0]=0;
    s->version=-1;
    s->copies=-1;
    int count=0;
    if (!hkl_store_has_identity(a) ||
        collect_copies(a->title_id,a->asset,strstr(a->asset,".zip")!=NULL,locations,&count)) return;
    s->copies=count;
    if (!count) return;
    strcpy(s->path,locations[0].path);
    if (count>1) { strcpy(s->second,locations[1].path); return; }
    char digest[65];
    if (real_kind(s->path)!=1 || file_sha(s->path,digest)) return;
    for (int i=0;s->history[i].hash;i++)
        if (!strcmp(digest,s->history[i].hash)) { s->version=i; break; }
}
enum Mode { INSTALL, UPDATE, REMOVE };
static int plan(const Row *s,enum Mode mode) {
#ifndef HKL_HOST_TEST
    // No distribution was cleared. The production inventory is read-only.
    (void)s; (void)mode;
    return HKL_BLOCKED;
#endif
    if (s->copies<0 || s->copies>1 || (s->copies && s->version<0)) return HKL_BLOCKED;
    struct hkl_store_selection sel=hkl_store_initial(s->copies?HKL_PRESENT:HKL_ABSENT);
    if (mode==INSTALL && !s->copies) hkl_store_toggle(&sel);
    else if (mode==REMOVE && s->copies) hkl_store_toggle(&sel);
    else if (mode!=UPDATE || !s->copies) return HKL_NOOP;
    return hkl_store_plan_for(&s->history->app,&sel,
        !s->copies?HKL_RELEASE_INSTALL_VERIFIED:
        s->version>0?HKL_RELEASE_NEWER_VERIFIED:HKL_RELEASE_CURRENT);
}
static const char *status(const Row *s) {
    return !*s->history->app.title_id?"ID sin verificar":s->copies<0?"Lectura incompleta":s->copies>1?DUPE:!s->copies?"Sin instalar":
        s->version<0?UNKNOWN:s->version?"Actualización disponible":"Versión identificada";
}
static int same(const Row *a,const Row *b) {
    return a->copies==b->copies && a->version==b->version && !strcmp(a->path,b->path);
}
#ifdef HKL_HOST_TEST
static int fail_commit;
static int download_release(const Release *,const char *);
#else
static int download_release(const Release *r,const char *part) {
    char url[512];
    int n=snprintf(url,sizeof url,"https://github.com/%s/releases/download/%s/%s",
        r->app.repository,r->tag,r->app.asset);
    return n<0 || n>=(int)sizeof url || http_get(url,part,256u*1024*1024);
}
#endif
static int valid(const char *path,const char *hash) {
    char digest[65];
    return real_kind(path)==1 && !file_sha(path,digest) && !strcmp(hash,digest);
}
// Unique, same-volume recovery directory. Never remove a user's existing file.
static int apply(Row *s,enum Mode mode,int confirmed) {
    int op=plan(s,mode);
    if (op==HKL_NOOP) return 0;
    if (op==HKL_BLOCKED || (op==HKL_REMOVE && !confirmed)) return -1;
    char dest[1024],dir[1024],old[1100],part[1100];
    Row now=*s;
    scan(&now);
    if (!same(s,&now)) return -1;
    if (op==HKL_INSTALL) {
        if (real_kind(ROOT)==0 && mkdir(ROOT,0755)) return -1;
        if (real_kind(ROOT)!=2 || snprintf(dest,sizeof dest,ROOT "/%s",s->history->app.asset)>=(int)sizeof dest) return -1;
    } else strcpy(dest,s->path);
    const char *slash=strrchr(dest,'/');
    if (!slash) return -1;
    int made=0;
    for (int i=0;i<100;i++) {
        if (snprintf(dir,sizeof dir,"%.*s/.hkl-%s-%lld-%d",(int)(slash-dest),dest,
            s->history->app.title_id,(long long)time(NULL),i)>=(int)sizeof dir) return -1;
        if (!mkdir(dir,0700)) { made=1; break; }
        if (errno!=EEXIST) return -1;
    }
    if (!made) return -1;
    snprintf(old,sizeof old,"%s/previous",dir);
    snprintf(part,sizeof part,"%s/download",dir);
    int rc=-1;
    if (op!=HKL_REMOVE && (download_release(s->history,part) || !valid(part,s->history->hash))) goto done;
    scan(&now);
    if (!same(s,&now)) goto done;
    if (op!=HKL_INSTALL && rename(dest,old)) goto done;
    if (op==HKL_REMOVE) { rc=0; goto done; }
#ifdef HKL_HOST_TEST
    if (fail_commit) goto rollback;
#endif
    if (real_kind(dest)!=0 || rename(part,dest)) goto rollback;
    if (valid(dest,s->history->hash)) { rc=0; goto done; }
    if (rename(dest,part)) { rc=-2; goto done; }
rollback:
    if (op==HKL_UPDATE && (real_kind(dest)!=0 || rename(old,dest))) rc=-2;
done:
    unlink(part);
    rmdir(dir);
    scan(s);
    return rc;
}
static int batch(Row *rows,int n,enum Mode mode,int all,int confirmed,int *failed) {
    int ok=0;
    *failed=0;
    if (mode==REMOVE && (all || !confirmed)) return 0;
    for (int i=0;i<n;i++) {
        Row *s=rows+i;
        if ((!all && !s->marked) || plan(s,mode)<=HKL_NOOP) continue;
        if (apply(s,mode,confirmed)) ++*failed;
        else { ++ok; s->marked=0; }
    }
    return ok;
}
