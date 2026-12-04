#!/usr/bin/env python3
"""Patch the checksum-verified AutoUpdate 0.2.0 sources for 0.2.1."""
from pathlib import Path
import hashlib
import sys

def load(name, sha):
    p=Path("autoupdate")/name
    assert hashlib.sha256(p.read_bytes()).hexdigest()==sha, name
    return p,p.read_text()

def rep(s,a,b):
    assert s.count(a)==1, a
    return s.replace(a,b)

# Registration is kept behind the original physical-test/manual publish gate.
p,s=load("register.py","df185ec611e9cd285e98549ee3c5b5ae7974e082c70c3fa92dcae2ac4207e4f8")
s=rep(s,"incluidas betas catalogadas. No instala nuevos ni los ejecuta.","incluidas betas catalogadas. Refresca el catalogo mediante la API y registra resultados en /data/hiddenkernel-autoupdate.log. No instala nuevos ni los ejecuta.")
p.write_text(s)

if "--register-only" in sys.argv:
    sys.exit(0)

p,s=load("main.c","bfa2f02ca27878ad4c418a1fbd82b6766eb5b137769bf741c35929296c71a12d")
s=rep(s,"AutoUpdate 0.2.0","AutoUpdate 0.2.1")
s=rep(s,"#include <signal.h>","#include <signal.h>\n#include <stdarg.h>\n#include <sys/stat.h>")
s=rep(s,"typedef struct { char id[128]; } item_id;",r'''typedef struct { char id[128]; char version[64]; } item_id;
static FILE *report;
static void diag(const char *fmt,...){
 va_list ap;va_start(ap,fmt);vfprintf(stderr,fmt,ap);va_end(ap);
 if(report){va_start(ap,fmt);vfprintf(report,fmt,ap);va_end(ap);fflush(report);}
}
static void open_report(void){
#ifndef HKL_HOST_TEST
 int fd=open("/data/hiddenkernel-autoupdate.log",O_WRONLY|O_CREAT|O_NOFOLLOW|O_NONBLOCK,0600);
 struct stat st;
 if(fd<0)return;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_nlink!=1||ftruncate(fd,0)){close(fd);return;}
 report=fdopen(fd,"w");if(!report)close(fd);
#endif
}''')
s=rep(s,"strcpy(items[n++].id,id);",r'''if(!strfield(j,k,"version",items[n].version,sizeof(items[n].version))){
   diag("SKIP %s: missing/invalid version\n",id);continue;
  }
  strcpy(items[n++].id,id);''')
s=rep(s,r'''static int get_status(const char *id,response *r,json *j){char path[256];snprintf(path,sizeof(path),"status?id=%s",id);''',r'''static int get_status(const char *id,int refresh,response *r,json *j){char path[256];snprintf(path,sizeof(path),"status?id=%s%s",id,refresh?"&refresh=1":"");''')
# Keep the PLDMGR update rules and source allowlist, and refuse a stale/mismatched
# snapshot. No direct replacement or launch.
a=s.index("static int eligible("); b=s.index("static int update_slot(",a)
s=s[:a]+r'''static int source_index(const char *s){
 for(size_t i=0;i<sizeof(sources)/sizeof(*sources);i++)if(!strcmp(s,sources[i]))return (int)i;
 return -1;
}
static int refresh_needed(const json *j,int arr,const item_id *item,int *attempted){
 int needed=0;
 for(int k=arr+1;k<j->t[arr].end;k=j->t[k].end){
  char source[512],kind[16],latest[64];
  if(!strfield(j,k,"kind",kind,sizeof(kind))||strcmp(kind,"repo")||
     !strfield(j,k,"source_url",source,sizeof(source))||!allowed_source(source))continue;
  int i=source_index(source);if(i<0)continue;
  if(!attempted[i]&&(truth(j,k,"updatable",'t')||
       truth(j,k,"stale",'t')||eq(j,field(j,k,"reason"),"not_in_catalog"))){
   /* Request once per installed source/run, including checksum-only changes.
      PLDMGR enforces its own two-minute refresh limit. */
   attempted[i]=1;needed=1;
  }
  if(strfield(j,k,"latest_version",latest,sizeof(latest))&&strcmp(latest,item->version))
   diag("CACHE %s: PLDMGR=%s GitHub=%s\n",item->id,latest,item->version);
 }
 return needed;
}
static int eligible(const json *j,int o,const item_id *item,char slot[256],int *errors){
 const char *id=item->id;char source[512],kind[16],reason[128],latest[64],installed[64];
 size_t n=strlen(id);
 if(!strfield(j,o,"kind",kind,sizeof(kind))||strcmp(kind,"repo")){
  diag("SKIP %s: local or unsupported slot\n",id);return 0;
 }
 if(!strfield(j,o,"source_url",source,sizeof(source))||!allowed_source(source)){
  diag("SKIP %s: source is not HiddenKernel\n",id);return 0;
 }
 if(!truth(j,o,"updatable",'t')){
  if(!strfield(j,o,"reason",reason,sizeof(reason)))strcpy(reason,"unknown");
  diag("SKIP %s: PLDMGR %s\n",id,reason);(*errors)++;return 0;
 }
 if(!truth(j,o,"stale",'f')){
  diag("SKIP %s: stale/unavailable catalog\n",id);(*errors)++;return 0;
 }
 if(!strfield(j,o,"latest_version",latest,sizeof(latest))||strcmp(latest,item->version)){
  diag("SKIP %s: catalog differs from GitHub (%s); retry after refresh limit\n",id,item->version);(*errors)++;return 0;
 }
 if(!strfield(j,o,"installed_version",installed,sizeof(installed)))strcpy(installed,"unknown");
 if(!truth(j,o,"update_available",'t')){
  diag("NO UPDATE %s: installed %s, catalog %s (PLDMGR decision)\n",id,installed,latest);return 0;
 }
 if(!strfield(j,o,"slot",slot,256)||strncmp(slot,"repo/",5)||strncmp(slot+5,id,n)||slot[5+n]!='@'||!slot[6+n]){
  diag("SKIP %s: invalid slot\n",id);(*errors)++;return 0;
 }
 diag("UPDATE AVAILABLE %s: %s -> %s\n",id,installed,latest);return 1;
}
'''+s[b:]
s=rep(s,"if(curl_global_init(CURL_GLOBAL_DEFAULT)){close(fd);return 1;}","open_report();\n diag(\"HiddenKernel AutoUpdate v0.2.1\\n\");\n if(curl_global_init(CURL_GLOBAL_DEFAULT)){if(report)fclose(report);close(fd);return 1;}")
s=rep(s,"for(int pass=0;pass<2;pass++)for(int i=0;i<count;i++){","int attempted[sizeof(sources)/sizeof(*sources)]={0};\n for(int pass=0;pass<2;pass++)for(int i=0;i<count;i++){")
s=rep(s,r'''if(!get_status(id,r,j)){fprintf(stderr,"Cannot check %s; skipping\n",id);errors++;break;}
   int arr=field(j,0,"slots");if(arr<0||j->t[arr].type!='[')break;
   char slot[256];int found=0;for(int k=arr+1;k<j->t[arr].end;k=j->t[k].end){if(eligible(j,k,id,slot)){found=1;break;}}''',r'''if(!get_status(id,0,r,j)){diag("ERROR %s: status failed\n",id);errors++;break;}
   int arr=field(j,0,"slots");if(arr<0||j->t[arr].type!='['){errors++;break;}
   if(!tries&&refresh_needed(j,arr,&items[i],attempted)){
    diag("REFRESH %s: requesting PLDMGR catalog refresh\n",id);
    if(!get_status(id,1,r,j)){diag("ERROR %s: refresh failed\n",id);errors++;break;}
    arr=field(j,0,"slots");if(arr<0||j->t[arr].type!='['){errors++;break;}
   }
   if(arr+1==j->t[arr].end){diag("SKIP %s: not installed\n",id);break;}
   char slot[256];int found=0;for(int k=arr+1;k<j->t[arr].end;k=j->t[k].end){if(eligible(j,k,&items[i],slot,&errors)){found=1;break;}}''')
s=rep(s,r'''printf("Eligible: %s (%s)%s\n",id,slot,dry?" [dry-run]":"");''',r'''diag("ELIGIBLE %s (%s)%s\n",id,slot,dry?" [dry-run]":"");''')
s=rep(s,"if(result<0)goto done;if(result==0)break;updates++;",r'''if(result<0){diag("ERROR %s: update failed or uncertain; stop\n",id);errors++;goto done;}
   if(result==0){diag("NO CHANGE %s: PLDMGR declined update\n",id);break;}
   updates++;diag("UPDATED %s\n",id);''')
s=rep(s,r'''printf("HiddenKernel AutoUpdate: %d updated; %d check errors; no payload launched.\n",updates,errors);rc=errors?1:0;
 done:free(items);free(j);free(r);curl_global_cleanup();close(fd);return rc;''',r'''rc=errors?1:0;
 done:diag("RESULT: %d updated; %d check errors; exit=%d; no payload launched.\n",updates,errors,rc);
 free(items);free(j);free(r);curl_global_cleanup();if(report)fclose(report);close(fd);return rc;''')
s=s.replace('fprintf(stderr,"Skipping %s: missing valid SHA-256\\n",id)','diag("SKIP %s: missing valid SHA-256\\n",id)').replace('fprintf(stderr,"PLM API unavailable or disabled\\n")','diag("PLM API unavailable or disabled\\n")').replace('fprintf(stderr,"Catalog unavailable, invalid or empty; no updates made.\\n")','diag("Catalog unavailable, invalid or empty; no updates made.\\n")').replace('fprintf(stderr,"Update uncertain/failed HTTP %ld; stop, check PLM logs/status.\\n",code)','diag("Update uncertain/failed HTTP %ld; stop, check PLM logs/status.\\n",code)').replace('printf("Payload Manager: self-update blocked by official API.\\n")','diag("Payload Manager: self-update blocked by official API.\\n")')
p.write_text(s)

p,s=load("test_host.py","0f82ed8d192857e32b9bbf61195b17941170654e3cd488e48a00fad0bd4ae882")
s=rep(s,"'ps5upload','kstuff-ng','vi-patch','shadowmountplus','uninstalled'","'ps5upload','hiddenkernel-4stores','kstuff-ng','vi-patch','shadowmountplus','uninstalled'")
s=rep(s,"def slot(name, **kwargs):","def version(i):\n    return {'hiddenkernel-4stores':'1.3.1-beta+6382f90','shadowmountplus':'1.7beta13','downgrade':'v0.9.9','same-checksum-change':'v1.0.0'}.get(i,'v1.0.1')\ndef slot(name, **kwargs):")
s=rep(s,"dict(id=i,checksum=", "dict(id=i,version=version(i),checksum=")
s=rep(s,"ident=q['id'][0]; self.server.checked.append(ident)","ident=q['id'][0]; self.server.checked.append(ident)\n        if q.get('refresh')==['1']:\n            self.server.refreshes.append(ident)\n            if not self.server.refresh_blocked:self.server.cache_old=False")
s=rep(s,"'uninstalled':[], 'foreign':",r"""'hiddenkernel-4stores':[slot(ident,installed_version='0.2.0-beta+bf153e2',latest_version='0.2.0-beta+bf153e2' if self.server.cache_old else version(ident),update_available=not self.server.cache_old)],
            'uninstalled':[], 'foreign':""")
s=rep(s,"s.bad_catalog=False\nt=threading", "s.bad_catalog=False;s.cache_old=True;s.refresh_blocked=False;s.refreshes=[]\nt=threading")
s=rep(s,"subprocess.run([binary,'--dry-run'],check=True,timeout=10); assert not s.posts\n    subprocess.run([binary],check=True,timeout=10)",r"""# Stale slot is now reported as a check error instead of silently skipped.
    r=subprocess.run([binary,'--dry-run'],capture_output=True,timeout=10)
    assert r.returncode==1 and not s.posts and s.refreshes==['ps5upload']
    assert b'UPDATE AVAILABLE hiddenkernel-4stores' in r.stderr
    s.cache_old=True;s.refresh_blocked=True;s.refreshes=[]
    r=subprocess.run([binary,'--dry-run'],capture_output=True,timeout=10)
    assert r.returncode==1 and not s.posts and b'catalog differs from GitHub' in r.stderr
    assert s.refreshes==['ps5upload']
    s.cache_old=True;s.refresh_blocked=False;s.refreshes=[]
    r=subprocess.run([binary],capture_output=True,timeout=10)
    assert r.returncode==1 and b'UPDATED hiddenkernel-4stores' in r.stderr
    assert s.refreshes==['ps5upload']""")
s=rep(s,"expected=['ps5upload','kstuff-ng'","expected=['ps5upload','hiddenkernel-4stores','kstuff-ng'")
p.write_text(s)

