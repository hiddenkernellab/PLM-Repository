#!/usr/bin/env python3
"""Apply clean-install changes to the checksum-verified legacy source."""
from pathlib import Path
import hashlib
import sys

p = Path(sys.argv[1])
s = p.read_text()
assert hashlib.sha256(p.read_bytes()).hexdigest() == "4741fcc586f5bd8f60cef3443e99fdde376c53bc7aa4a07a2cb094ffdf917cb2"
s = s.replace('#define TMP_ROOT ROOT "/.hkl-install"', '''#ifdef HKL_HOST_TEST
#define TMP_ROOT ROOT "/.hkl-install"
#else
#define TMP_ROOT "/data/.hkl-stores-recovery"
#endif''')
s = s.replace('#define ROOT "/mnt/data/HiddenKernel_Tiendas/tests/homebrew"\n#define ROOT_ETAHEN "/mnt/data/HiddenKernel_Tiendas/tests/etaHEN/games"', '''#ifndef ROOT
#define ROOT "/mnt/data/HiddenKernel_Tiendas/tests/homebrew"
#endif
#ifndef ROOT_ETAHEN
#define ROOT_ETAHEN "/mnt/data/HiddenKernel_Tiendas/tests/etaHEN/games"
#endif''')
start = s.index("/* Only locations that ShadowMountPlus scans")
end = s.index("typedef struct {const char*title;const char*repo;", start)
s = s[:start] + r'''
/* Only exact, known application paths in the two allowed roots.
 * Never follow symlinks, never delete arbitrary paths or shared legacy IDs.
 * Move old copies outside the scan roots and retain them for recovery.
 */
static const char *const store_roots[] = {ROOT, ROOT_ETAHEN};
#define MAX_COPIES 24
typedef struct {char path[PATH_MAX_LOCAL];char backup[PATH_MAX_LOCAL];} old_copy;
static int real_kind(const char *p){
 struct stat st;
 if(lstat(p,&st))return errno==ENOENT?0:-1;
 if(S_ISREG(st.st_mode))return 1;
 if(S_ISDIR(st.st_mode))return 2;
 return -1;
}
static int add_copy(old_copy *old,int *count,const char *root,const char *name,int kind){
 char path[PATH_MAX_LOCAL];
 if(snprintf(path,sizeof path,"%s/%s",root,name)>=(int)sizeof path)return -1;
 int k=real_kind(path);
 if(!k)return 0;
 if(k!=kind){logline("UNSAFE path: %s",path);return -1;}
 for(int j=0;j<*count;j++)if(!strcmp(old[j].path,path))return 0;
 if(*count>=MAX_COPIES)return -1;
 strcpy(old[*count].path,path);(*count)++;
 logline("FOUND: %s",path);return 0;
}
static int collect_copies(const char *titleid,const char *filename,int zip,old_copy *old,int *count){
 const char *suffixes[]={".ffpkg",".exfat"};
 *count=0;
 for(unsigned i=0;i<sizeof(store_roots)/sizeof(store_roots[0]);i++){
  const char *r=store_roots[i];int k=real_kind(r);
  if(!k)continue;
  if(k!=2)return -1;
  if(!zip&&add_copy(old,count,r,filename,1))return -1;
  if(add_copy(old,count,r,titleid,2))return -1;
  for(unsigned j=0;j<2;j++){
   char name[128];if(snprintf(name,sizeof name,"%s%s",titleid,suffixes[j])>=(int)sizeof name)return -1;
   if(add_copy(old,count,r,name,1))return -1;
  }
  if(!strcmp(titleid,"PPSA99058")){
   if(add_copy(old,count,r,"Overdrive-PPSA99058.exfat",1)||
      add_copy(old,count,r,"Overdrive",2)||
      add_copy(old,count,r,"Overdrive.ffpkg",1))return -1;
  }
  if(!strcmp(titleid,"PPSA11453")){
   if(add_copy(old,count,r,"PPSA01453",2)||
      add_copy(old,count,r,"PPSA01453.ffpkg",1)||
      add_copy(old,count,r,"PPSA01453.exfat",1))return -1;
  }
  if(!strcmp(titleid,"PPSA99177")||!strcmp(titleid,"PPSA11453")){
   /* Shared historical ID: do not guess ownership. */
   const char *legacy[]={"ORBT00001","ORBT00001.ffpkg","ORBT00001.exfat"};
   for(unsigned j=0;j<3;j++){
    char path[PATH_MAX_LOCAL];
    if(snprintf(path,sizeof path,"%s/%s",r,legacy[j])>=(int)sizeof path)return -1;
    if(real_kind(path)!=0){logline("AMBIGUOUS LEGACY ID: %s; manual identification required",path);return -1;}
   }
  }
 }
 return 0;
}
static int clean_install(const char *part,const char *filename,const char *titleid,int zip,const char *digest){
 old_copy *old=calloc(MAX_COPIES,sizeof *old);if(!old)return -1;
 int count=0,moved=0,rc=-1;
 char tx[PATH_MAX_LOCAL],stage[PATH_MAX_LOCAL],dest[PATH_MAX_LOCAL],check[65];
 if(snprintf(tx,sizeof tx,TMP_ROOT "/%s-XXXXXX",titleid)>=(int)sizeof tx)goto done;
 if(!mkdtemp(tx))goto done;
 if(snprintf(stage,sizeof stage,"%s/new",tx)>=(int)sizeof stage||
    snprintf(dest,sizeof dest,"%s/%s",ROOT,zip?titleid:filename)>=(int)sizeof dest)goto done;
 /* Download digest has already been checked. Extract and verify before moving any old copy. */
 if(zip){
  if(mkdir(stage,0700)||unzip_prospero(part,stage)){logline("ZIP staging failed");goto done;}
 }else{
  if(rename(part,stage)||file_sha(stage,check)||strcmp(check,digest)){logline("Image staging failed");goto done;}
 }
 if(collect_copies(titleid,filename,zip,old,&count))goto done;
 for(int i=0;i<count;i++){
  if(snprintf(old[i].backup,sizeof old[i].backup,"%s/old-%02d",tx,i)>=(int)sizeof old[i].backup)goto done;
 }
 /* Record original locations before the first move; retained if interrupted. */
 char manifest[PATH_MAX_LOCAL];
 if(snprintf(manifest,sizeof manifest,"%s/recovery.tsv",tx)>=(int)sizeof manifest)goto done;
 FILE *mf=fopen(manifest,"wx");if(!mf)goto done;
 int bad=0;
 for(int i=0;i<count;i++)if(fprintf(mf,"%s\t%s\n",old[i].backup,old[i].path)<0)bad=1;
 if(fflush(mf)||fsync(fileno(mf)))bad=1;
 if(fclose(mf))bad=1;
 if(bad)goto done;
 logline("CLEAN: %s, %d old copies; recovery: %s",titleid,count,tx);
 for(;moved<count;moved++){
  if(rename(old[moved].path,old[moved].backup)){
   logline("Cannot move %s errno %d",old[moved].path,errno);goto rollback;
  }
 }
 if(real_kind(dest)!=0){logline("Destination unexpectedly exists");goto rollback;}
 /* Never overwrite; the old paths have already been evacuated. */
 if(rename(stage,dest)){logline("Install move failed errno %d",errno);goto rollback;}
 rc=0;logline("CLEAN INSTALLED: %s; backups outside scan roots: %s",dest,tx);
 goto done;
rollback:
 while(moved>0){
  --moved;
  if(real_kind(old[moved].path)!=0||rename(old[moved].backup,old[moved].path))
   logline("RECOVERY REQUIRED: %s -> %s",old[moved].backup,old[moved].path);
 }
done:
 free(old);return rc;
}

''' + s[end:]
s = s.replace('"Overdrive.exfat","Overdrive",0', '"Overdrive.exfat","PPSA99058",0')
s = s.replace('"PPSA01453.ffpkg","PPSA01453",0', '"PPSA11453.exfat","PPSA11453",0')
# Do not silently downgrade when a new release changes its asset name.
s = s.replace('/releases?per_page=12', '/releases/latest')
start = s.index(" const char *root=ROOT;int other_format=0;")
end = s.index(" if(get_asset(",start)
s = s[:start]+s[end:]
start = s.index(" int rc;\n if(e->zip){",s.index("static int install_one"))
end = s.index(" return rc;",start)
s = s[:start]+r''' int rc=clean_install(part,e->file,e->titleid,e->zip,actual);
 unlink(part);
 if(rc==0)logline("INSTALLED: %s",e->title);
 else logline("FAILED: %s; see recovery log",e->title);
 char msg[160];snprintf(msg,sizeof msg,"%s: %s",e->title,rc?"ERROR":"instalacion limpia OK");notify(msg);
'''+s[end:]
s = s.replace('if(ensure_dir(ROOT)||ensure_dir(TMP_ROOT))','if(ensure_dir(ROOT)||real_kind(ROOT)!=2||ensure_dir(TMP_ROOT)||real_kind(TMP_ROOT)!=2||chmod(TMP_ROOT,0700))')
s = s.replace('5 Stores v1.2 dual-path','5 Stores v1.3 clean-install')
s = s.replace('for(unsigned i=0;i<sizeof(targets)/sizeof(targets[0]);i++){\n  if(install_one(&targets[i]))fail++;else ok++;\n }', '''for(unsigned i=0;i<sizeof(targets)/sizeof(targets[0]);i++){
  if(install_one(&targets[i]))fail++;else ok++;
 }''')
# Refuse concurrent runs before any shared download files are touched.
needle = ' glog=fopen(ROOT "/HiddenKernel-4Stores.log","a");'
s = s.replace(needle, ''' int lock=open(TMP_ROOT "/install.lock",O_WRONLY|O_CREAT|O_EXCL,0600);
 if(lock<0){notify("Instalador ocupado o recuperacion pendiente; ver registro");return 2;}
 close(lock);
'''+needle)
s = s.replace('net_close();if(glog)fclose(glog);return 1;', 'net_close();if(glog)fclose(glog);unlink(TMP_ROOT "/install.lock");return 1;')
s = s.replace(' return fail?1:0;', ' unlink(TMP_ROOT "/install.lock");\n return fail?1:0;')
assert "static int clean_install(" in s and "detect_store_location(" not in s
p.write_text(s)
