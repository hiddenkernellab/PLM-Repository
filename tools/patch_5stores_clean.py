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
/* Only exact, known application paths in documented scan roots.
 * Never follow symlinks, never delete arbitrary paths or shared legacy IDs.
 * Move old copies outside the scan roots and retain them for recovery.
 */
static const char *const store_roots[] = {ROOT, ROOT_ETAHEN};
#ifndef HKL_MOUNT_ROOT
#define HKL_MOUNT_ROOT "/mnt"
#endif
#define MAX_COPIES 384
typedef struct {char path[PATH_MAX_LOCAL];char backup[PATH_MAX_LOCAL];char volume[PATH_MAX_LOCAL];} old_copy;
static int real_kind(const char *p){
 struct stat st;
 if(lstat(p,&st))return errno==ENOENT?0:-1;
 if(S_ISREG(st.st_mode))return 1;
 if(S_ISDIR(st.st_mode))return 2;
 return -1;
}
static int add_copy(old_copy *old,int *count,const char *root,const char *name,int kind,const char *volume){
 char path[PATH_MAX_LOCAL];
 if(snprintf(path,sizeof path,"%s/%s",root,name)>=(int)sizeof path)return -1;
 int k=real_kind(path);
 if(!k)return 0;
 if(k!=kind){logline("UNSAFE path: %s",path);return -1;}
 for(int j=0;j<*count;j++)if(!strcmp(old[j].path,path))return 0;
 if(*count>=MAX_COPIES)return -1;
 if(volume){
  struct stat a,b;
  if(lstat(path,&a)||lstat(volume,&b)||a.st_dev!=b.st_dev)return -1;
  strcpy(old[*count].volume,volume);
 }
 strcpy(old[*count].path,path);(*count)++;
 logline("FOUND: %s",path);return 0;
}
static int collect_root(const char *titleid,const char *filename,int zip,old_copy *old,int *count,const char *r,const char *volume){
 const char *suffixes[]={".ffpkg",".exfat",".ffpfs",".ffpfsc",".zip"};
 int k=real_kind(r);
 if(!k)return 0;
 if(k!=2)return -1;
 if(volume){
  struct stat a,b;
  if(lstat(r,&a)||lstat(volume,&b)||a.st_dev!=b.st_dev)return -1;
 }
  if(!zip&&add_copy(old,count,r,filename,1,volume))return -1;
  if(add_copy(old,count,r,titleid,2,volume))return -1;
  for(unsigned j=0;j<sizeof(suffixes)/sizeof(suffixes[0]);j++){
   char name[128];if(snprintf(name,sizeof name,"%s%s",titleid,suffixes[j])>=(int)sizeof name)return -1;
   if(add_copy(old,count,r,name,1,volume))return -1;
  }
  if(!strcmp(titleid,"PPSA99058")){
   if(add_copy(old,count,r,"Overdrive-PPSA99058.exfat",1,volume)||
      add_copy(old,count,r,"Overdrive",2,volume)||
      add_copy(old,count,r,"Overdrive.ffpkg",1,volume))return -1;
  }
  if(!strcmp(titleid,"PPSA11453")){
   if(add_copy(old,count,r,"PPSA01453",2,volume))return -1;
   for(unsigned j=0;j<sizeof(suffixes)/sizeof(suffixes[0]);j++){
    char name[128];if(snprintf(name,sizeof name,"PPSA01453%s",suffixes[j])>=(int)sizeof name)return -1;
    if(add_copy(old,count,r,name,1,volume))return -1;
   }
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
 return 0;
}
static int collect_copies(const char *titleid,const char *filename,int zip,old_copy *old,int *count){
 *count=0;
 for(unsigned i=0;i<sizeof(store_roots)/sizeof(store_roots[0]);i++)
  if(collect_root(titleid,filename,zip,old,count,store_roots[i],NULL))return -1;
 struct stat parent;
 if(lstat(HKL_MOUNT_ROOT,&parent)||!S_ISDIR(parent.st_mode))return -1;
 for(unsigned i=0;i<10;i++){
  char vol[PATH_MAX_LOCAL],sub[PATH_MAX_LOCAL],eta[PATH_MAX_LOCAL];
  if(snprintf(vol,sizeof vol,HKL_MOUNT_ROOT "/%s%u",i<8?"usb":"ext",i<8?i:i-8)>=(int)sizeof vol)return -1;
  int k=real_kind(vol);if(!k)continue;if(k!=2)return -1;
  struct stat st;if(lstat(vol,&st))return -1;
#ifndef HKL_HOST_TEST
  if(st.st_dev==parent.st_dev){logline("SKIP unmounted volume: %s",vol);continue;}
#endif
  logline("SCAN EXTERNAL: %s",vol);
  if(collect_root(titleid,filename,zip,old,count,vol,vol))return -1;
  if(snprintf(sub,sizeof sub,"%s/homebrew",vol)>=(int)sizeof sub)return -1;
  if(collect_root(titleid,filename,zip,old,count,sub,vol))return -1;
  if(snprintf(eta,sizeof eta,"%s/etaHEN",vol)>=(int)sizeof eta)return -1;
  k=real_kind(eta);if(k==0)continue;if(k!=2)return -1;
  if(snprintf(sub,sizeof sub,"%s/games",eta)>=(int)sizeof sub)return -1;
  if(collect_root(titleid,filename,zip,old,count,sub,vol))return -1;
 }
 return 0;
}
/* Recovery on the SAME external volume: rename must not cross filesystems.
 * Hide images with extensionless names, keep folders below normal scan depth. */
static int external_backup(old_copy *old,const char *tx,int index){
 char base[PATH_MAX_LOCAL],run[PATH_MAX_LOCAL],hold[PATH_MAX_LOCAL];
 const char *name=strrchr(tx,'/');if(!name)return -1;
 if(snprintf(base,sizeof base,"%s/.hkl-stores-recovery",old->volume)>=(int)sizeof base||
    snprintf(run,sizeof run,"%s%s",base,name)>=(int)sizeof run||
    snprintf(hold,sizeof hold,"%s/hold",run)>=(int)sizeof hold)return -1;
 const char *dirs[]={base,run,hold};
 struct stat vol,st;
 if(lstat(old->volume,&vol)||!S_ISDIR(vol.st_mode))return -1;
 for(unsigned i=0;i<3;i++){
  int k=real_kind(dirs[i]);if(k<0||k==1)return -1;
  if(!k&&mkdir(dirs[i],0700))return -1;
  if(lstat(dirs[i],&st)||!S_ISDIR(st.st_mode)||st.st_dev!=vol.st_dev)return -1;
 }
 if(snprintf(old->backup,sizeof old->backup,"%s/old-%03d",hold,index)>=(int)sizeof old->backup)return -1;
 return real_kind(old->backup)==0?0:-1;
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
  if(mkdir(stage,0700)||unzip_store(part,stage,titleid)){logline("ZIP staging failed");goto done;}
 }else{
  if(rename(part,stage)||file_sha(stage,check)||strcmp(check,digest)){logline("Image staging failed");goto done;}
 }
 if(collect_copies(titleid,filename,zip,old,&count))goto done;
 for(int i=0;i<count;i++){
  if(old[i].volume[0]){
   if(external_backup(&old[i],tx,i))goto done;
  }else if(snprintf(old[i].backup,sizeof old[i].backup,"%s/old-%02d",tx,i)>=(int)sizeof old[i].backup)goto done;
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
  if(real_kind(old[moved].backup)!=0||rename(old[moved].path,old[moved].backup)){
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
s = s.replace('"PPSA01453.ffpkg","PPSA01453",0', '"PPSA11453.zip","PPSA11453",1')
# Generalize the existing checked ZIP extraction to a single expected Title ID.
s = s.replace("static int unzip_prospero(const char*zip,const char*staged){", "static int unzip_store(const char*zip,const char*staged,const char*titleid){\n char prefix[32],eboot[64];\n if(strlen(titleid)!=9||snprintf(prefix,sizeof prefix,\"%s/\",titleid)!=10||snprintf(eboot,sizeof eboot,\"%s/eboot.bin\",titleid)!=19)return -1;")
s = s.replace('strncmp(rel,"PPSA99000/",10)', 'strncmp(rel,prefix,10)')
s = s.replace('strcmp(rel,"PPSA99000/eboot.bin")','strcmp(rel,eboot)')
s = s.replace('Prospero ZIP missing eboot.bin','Store ZIP missing eboot.bin')
assert "static int unzip_store(" in s and "strncmp(rel,prefix,10)" in s and "strcmp(rel,eboot)" in s

# Do not silently downgrade when a new release changes its asset name.
s = s.replace('/releases?per_page=12', '/releases/latest')
start = s.index(" const char *root=ROOT;int other_format=0;")
end = s.index(" if(get_asset(",start)
s = s[:start]+s[end:]
# Use the known official full-install ZIP first; fall back only to a full image
# with the same current ID in the latest release. Never use update.zip or ELF.
old = ' if(get_asset(e->repo,e->file,url,expect)){logline("Cannot locate official release of %s",e->title);return -1;}'
new = r''' const char *file=e->file;int zip=e->zip;
 if(get_asset(e->repo,file,url,expect)){
  if(strcmp(e->titleid,"PPSA11453")){
   logline("Cannot locate official release of %s",e->title);return -1;
  }
  file="PPSA11453.ffpkg";zip=0;
  if(get_asset(e->repo,file,url,expect)){
   file="PPSA11453.exfat";
   if(get_asset(e->repo,file,url,expect)){
    logline("Cannot locate full official release of %s",e->title);return -1;
   }
  }
 }
 logline("SELECTED ASSET: %s",file);'''
assert old in s
s=s.replace(old,new)
s=s.replace('TMP_ROOT "/%s.part",e->file','TMP_ROOT "/%s.part",file')
start = s.index(" int rc;\n if(e->zip){",s.index("static int install_one"))
end = s.index(" return rc;",start)
s = s[:start]+r''' int rc=clean_install(part,file,e->titleid,zip,actual);
 unlink(part);
 if(rc==0)logline("INSTALLED: %s",e->title);
 else logline("FAILED: %s; see recovery log",e->title);
 char msg[160];snprintf(msg,sizeof msg,"%s: %s",e->title,rc?"ERROR":"instalacion limpia OK");notify(msg);
'''+s[end:]
s = s.replace('if(ensure_dir(ROOT)||ensure_dir(TMP_ROOT))','if(ensure_dir(ROOT)||real_kind(ROOT)!=2||ensure_dir(TMP_ROOT)||real_kind(TMP_ROOT)!=2||chmod(TMP_ROOT,0700))')
s = s.replace('5 Stores v1.2 dual-path','5 Stores v1.3.2 BlackBox formats')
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
