/* GPL-3.0-or-later. HiddenKernelLab 2026. Adapted from build-hkl-stores.yml (1.4) and tools/patch_5stores_clean.py. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#ifndef HKL_HOST_TEST
#include <curl/curl.h>
#include "assets_cacert_pem.h"
#endif
#if defined(HKL_HOST_TEST) || defined(HKL_LOCAL_ROOT)
#define ROOT "homebrew"
#define ROOT_ETAHEN "etaHEN/games"
#else
#define ROOT "/data/homebrew"
#define ROOT_ETAHEN "/data/etaHEN/games"
#endif
#define PATH_MAX_LOCAL 1024
#if defined(HKL_HOST_TEST) || defined(HKL_LOCAL_ROOT)
#define HKL_MOUNT_ROOT "mnt"
#endif
#define logline(...) ((void)0)
#include "../src/selection.h"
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
 const char *suffixes[]={".ffpkg",".exfat",".ffpfs",".ffpfsc"};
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
   if(add_copy(old,count,r,"PPSA01453",2,volume)||
      add_copy(old,count,r,"PPSA01453.ffpkg",1,volume)||
      add_copy(old,count,r,"PPSA01453.exfat",1,volume))return -1;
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
#if !defined(HKL_HOST_TEST) && !defined(HKL_LOCAL_ROOT)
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
/* SHA-256 without external crypto dependency. */
typedef struct {uint32_t s[8];uint64_t n;unsigned char b[64];size_t used;} sha_ctx;
static const uint32_t K[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static uint32_t rot(uint32_t x,int n){return(x>>n)|(x<<(32-n));}
static void sha_block(sha_ctx*c,const unsigned char*p){uint32_t w[64],a,b,d,e,f,g,h,i,t1,t2,s;for(int j=0;j<16;j++)w[j]=((uint32_t)p[j*4]<<24)|((uint32_t)p[j*4+1]<<16)|((uint32_t)p[j*4+2]<<8)|p[j*4+3];
 for(int j=16;j<64;j++){uint32_t u=w[j-15],v=w[j-2];w[j]=(rot(v,17)^rot(v,19)^(v>>10))+w[j-7]+(rot(u,7)^rot(u,18)^(u>>3))+w[j-16];}
 a=c->s[0];b=c->s[1];d=c->s[2];e=c->s[3];f=c->s[4];g=c->s[5];h=c->s[6];i=c->s[7];
 for(int j=0;j<64;j++){uint32_t z=rot(f,6)^rot(f,11)^rot(f,25);t1=i+z+((f&g)^(~f&h))+K[j]+w[j];s=rot(a,2)^rot(a,13)^rot(a,22);t2=s+((a&b)^(a&d)^(b&d));i=h;h=g;g=f;f=e+t1;e=d;d=b;b=a;a=t1+t2;}
 c->s[0]+=a;c->s[1]+=b;c->s[2]+=d;c->s[3]+=e;c->s[4]+=f;c->s[5]+=g;c->s[6]+=h;c->s[7]+=i;
}
static void sha_init(sha_ctx*c){static const uint32_t init[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};memcpy(c->s,init,sizeof init);c->n=0;c->used=0;}
static void sha_update(sha_ctx*c,const unsigned char*p,size_t n){c->n+=n;while(n){size_t take=64-c->used;if(take>n)take=n;memcpy(c->b+c->used,p,take);c->used+=take;p+=take;n-=take;if(c->used==64){sha_block(c,c->b);c->used=0;}}}
static void sha_final(sha_ctx*c,char hex[65]){uint64_t bits=c->n*8;unsigned char p=0x80;sha_update(c,&p,1);p=0;while(c->used!=56)sha_update(c,&p,1);unsigned char size[8];for(int j=0;j<8;j++)size[j]=(unsigned char)(bits>>(56-j*8));sha_update(c,size,8);static const char x[]="0123456789abcdef";for(int j=0;j<8;j++)for(int k=0;k<4;k++){unsigned char q=(c->s[j]>>(24-8*k))&255;hex[(j*4+k)*2]=x[q>>4];hex[(j*4+k)*2+1]=x[q&15];}hex[64]=0;}
static int file_sha(const char*p,char out[65]){FILE*f=fopen(p,"rb");if(!f)return -1;sha_ctx c;sha_init(&c);unsigned char b[8192];size_t n;while((n=fread(b,1,sizeof b,f))>0)sha_update(&c,b,n);int e=ferror(f);fclose(f);if(e)return -1;sha_final(&c,out);return 0;}
#ifndef HKL_HOST_TEST
#ifndef HKL_HOST_TEST
static int net_init(void){return curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK?0:-1;}
static void net_close(void){curl_global_cleanup();}
typedef struct {FILE*f;size_t total;size_t max;} http_sink;
static size_t on_data(char *p,size_t s,size_t nm,void *ctx){
 http_sink *o=ctx;if(nm && s>SIZE_MAX/nm)return 0;
 size_t n=s*nm;
 if(o->total>o->max||n>o->max-o->total)return 0;
 if(fwrite(p,1,n,o->f)!=n)return 0;
 o->total+=n;return n;
}
#endif
static int http_get(const char *url,const char*dest,size_t maxbytes){
 if(strncmp(url,"https://",8)!=0){logline("Non-HTTPS URL refused");return -1;}
 CURL *curl=curl_easy_init();if(!curl)return -1;
 FILE *f=fopen(dest,"wbx");if(!f){curl_easy_cleanup(curl);return -1;}
 http_sink sink={.f=f,.total=0,.max=maxbytes};
 struct curl_blob ca={.data=(void*)hk_cacert_pem,.len=hk_cacert_pem_len,.flags=CURL_BLOB_COPY};
 curl_easy_setopt(curl,CURLOPT_URL,url);
 curl_easy_setopt(curl,CURLOPT_USERAGENT,"HiddenKernelLab-Stores/2.0");
 curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,1L);
 curl_easy_setopt(curl,CURLOPT_MAXREDIRS,6L);
 curl_easy_setopt(curl,CURLOPT_REDIR_PROTOCOLS_STR,"https");
 curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);
 curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
 curl_easy_setopt(curl,CURLOPT_CAINFO_BLOB,&ca);
 curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,20L);
 curl_easy_setopt(curl,CURLOPT_LOW_SPEED_TIME,40L);
 curl_easy_setopt(curl,CURLOPT_LOW_SPEED_LIMIT,1L);
 curl_easy_setopt(curl,CURLOPT_MAXFILESIZE_LARGE,(curl_off_t)maxbytes);
 curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,on_data);
 curl_easy_setopt(curl,CURLOPT_WRITEDATA,&sink);
 CURLcode err=curl_easy_perform(curl);long status=0;
 curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status);
 curl_easy_cleanup(curl);
 int failed=err!=CURLE_OK||status!=200||sink.total==0;
 if(fflush(f)||fsync(fileno(f)))failed=1;
 if(fclose(f))failed=1;
 if(failed){logline("HTTPS failed: curl=%d HTTP=%ld (%s)",(int)err,status,url);unlink(dest);}
 return failed?-1:0;
}
#endif
