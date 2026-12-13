/* SPDX-License-Identifier: GPL-3.0-or-later
 * Adapted from HiddenKernelLab Stores 1.4 ZIP reader. Only verified EmuStore archives. */
#include <zlib.h>
#define ZIP_FILE_MAX (64u<<20)
#define ZIP_TOTAL_MAX (192u<<20)
static int ensure_dir(const char *p) {
    int k=real_kind(p);
    return k==2?0:k==0?mkdir(p,0755):-1;
}
static int write_all(FILE *f,const void *p,size_t n) {return fwrite(p,1,n,f)!=n;}
static uint16_t rd16(const unsigned char*p){return(uint16_t)(p[0]|p[1]<<8);}
static uint32_t rd32(const unsigned char*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int safe_relative(const char*p){if(!*p||p[0]=='/'||strstr(p,"\\")||strstr(p,".."))return 0;for(const unsigned char*q=(const unsigned char*)p;*q;q++)if(*q<32)return 0;return 1;}
static int mkdir_parents(char*p){for(char*q=p+1;*q;q++)if(*q=='/'){char old=*q;*q=0;if(ensure_dir(p)){*q=old;return -1;}*q=old;}return 0;}
static int unzip_emustore(const char*zip,const char*staged){
 FILE*f=fopen(zip,"rb");if(!f)return -1;int rc=-1;unsigned char h[46],local[30],buf[4096],out[4096];
 if(fseek(f,0,SEEK_END))goto done;
 long end=ftell(f);if(end<22)goto done;
 long base=end-22-65535;if(base<0)base=0;long eocd=-1;
 for(long i=end-22;i>=base;i--){unsigned char sig[4];if(fseek(f,i,SEEK_SET)||fread(sig,1,4,f)!=4)goto done;if(rd32(sig)==0x06054b50){eocd=i;break;}}
 if(eocd<0)goto done;
 unsigned char e[22];if(fseek(f,eocd,SEEK_SET)||fread(e,1,22,f)!=22)goto done;
 uint16_t count=rd16(e+10);uint32_t cdir_size=rd32(e+12),cdir_off=rd32(e+16);
 if(rd16(e+4)||rd16(e+6)||!count||count>2048||cdir_off>=(uint32_t)end||(uint64_t)cdir_off+cdir_size>(uint64_t)end)goto done;
 long cursor=(long)cdir_off;uint64_t total=0;int files=0,has_eboot=0;
 for(unsigned j=0;j<count;j++){
  if(cursor+46>end||fseek(f,cursor,SEEK_SET)||fread(h,1,46,f)!=46||rd32(h)!=0x02014b50)goto done;
  uint16_t flags=rd16(h+8),method=rd16(h+10),namelen=rd16(h+28),exlen=rd16(h+30),comment=rd16(h+32);
  uint32_t crc=rd32(h+16),csize=rd32(h+20),usize=rd32(h+24),offset=rd32(h+42);
  uint32_t ext=rd32(h+38); /* Unixes encode file type in high mode word. */
  if(!namelen||namelen>=256||csize==UINT32_MAX||usize==UINT32_MAX||offset==UINT32_MAX||
     (flags&1)||(method!=0&&method!=8)||usize>ZIP_FILE_MAX||total+usize>ZIP_TOTAL_MAX)goto done;
  cursor+=46+namelen+exlen+comment;if(cursor>end)goto done;
  char rel[256];if(fread(rel,1,namelen,f)!=namelen)goto done;rel[namelen]=0;
  if(strlen(rel)!=namelen||strstr(rel,"//")||strstr(rel,"/./")||strncmp(rel,"PPSA97631/",10)!=0||!safe_relative(rel))goto done;
  if((ext>>16&0170000)==0120000)goto done; /* Refuse symlinks. */
  const char *localrel=rel+10;if(!*localrel)continue;
  char path[PATH_MAX_LOCAL];if(snprintf(path,sizeof path,"%s/%s",staged,localrel)>=(int)sizeof path)goto done;
  size_t rn=strlen(rel);if(rel[rn-1]=='/'){if(mkdir_parents(path)||ensure_dir(path))goto done;continue;}
  if(mkdir_parents(path)||real_kind(path)!=0)goto done;
  if(fseek(f,offset,SEEK_SET)||fread(local,1,30,f)!=30||rd32(local)!=0x04034b50)goto done;
  if(rd16(local+26)!=namelen||rd16(local+8)!=method||fread(buf,1,namelen,f)!=namelen||memcmp(buf,rel,namelen))goto done;
  long dataoff=(long)offset+30+rd16(local+26)+rd16(local+28);
  if(dataoff<0||(uint64_t)dataoff+csize>(uint64_t)end||fseek(f,dataoff,SEEK_SET))goto done;
  FILE*o=fopen(path,"wbx");if(!o)goto done;
  uint32_t check=crc32(0,Z_NULL,0);uint64_t produced=0;int good=1;
  if(method==0){if(csize!=usize)good=0;uint32_t left=csize;
   while(good&&left){size_t want=left>sizeof buf?sizeof buf:left;size_t n=fread(buf,1,want,f);if(n!=want||write_all(o,buf,n)){good=0;break;}check=crc32(check,buf,(uInt)n);produced+=n;left-=(uint32_t)n;}
  } else {
   z_stream z;memset(&z,0,sizeof z);if(inflateInit2(&z,-MAX_WBITS)!=Z_OK)good=0;
   uint32_t left=csize;int finished=0;
   while(good&&!finished){if(z.avail_in==0&&left){size_t want=left>sizeof buf?sizeof buf:left;size_t n=fread(buf,1,want,f);if(n!=want){good=0;break;}left-=(uint32_t)n;z.next_in=buf;z.avail_in=(uInt)n;}
    z.next_out=out;z.avail_out=sizeof out;int ret=inflate(&z,Z_NO_FLUSH);size_t written=sizeof out-z.avail_out;
    if(produced+written>usize||write_all(o,out,written)){good=0;break;}
    check=crc32(check,out,(uInt)written);produced+=written;
    if(ret==Z_STREAM_END)finished=1;
    else if(ret!=Z_OK||(z.avail_in==0&&left==0&&written==0))good=0;
   }
   if(good&&(!finished||left||z.avail_in))good=0;
   inflateEnd(&z);
  }
  if(fflush(o)||fsync(fileno(o)))good=0;
  if(fclose(o))good=0;
  if(!good||produced!=usize||check!=crc)goto done;
  if(!strcmp(localrel,"eboot.bin") && chmod(path,0755))goto done;
  total+=usize;files++;if(strcmp(rel,"PPSA97631/eboot.bin")==0)has_eboot=1;
 }
 if(!has_eboot||files==0){logline("EmuStore ZIP missing eboot.bin");goto done;}rc=0;
done:fclose(f);return rc;
}
