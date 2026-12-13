// SPDX-License-Identifier: GPL-3.0-or-later
#include "visuals.h"
#include <stdarg.h>
#define INK 0xf3f7ff
#define FADE 0xb1c3de
#define MINT 0x62e3be
#define NIGHT 0x091323
static unsigned *pixels;
static void pixel(int x,int y,unsigned c) {
    if ((unsigned)x>=1920 || (unsigned)y>=1080) return;
#ifdef PREVIEW
    pixels[y*1920+x]=c;
#else
    // BlackBearReloaded, ps5-native-app-boilerplate (2026), GPL-3.0-or-later.
    unsigned off=((y<<4)&0x70)^((y<<5)&0xf00)^((y<<9)&0x1000)^((y<<8)&0x4000)
        ^((x<<2)&12)^((x<<5)&0x380)^((x<<4)&0x400)^((x<<6)&0x800)^((x<<9)&0xa000);
    pixels[(((y>>7)*15+(x>>7))<<14)+(off>>2)]=0xff000000|(c>>16)|(c&0xff00)|((c&255)<<16);
#endif
}
static void box(int x,int y,int w,int h,unsigned c) {
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) pixel(x+i,y+j,c);
}
static unsigned blend(unsigned a,unsigned b,unsigned t) {
    unsigned c=0;
    for(int i=0;i<=16;i+=8)
        c|=((((a>>i)&255)*t+((b>>i)&255)*(255-t))/255)<<i;
    return c;
}
static void label(int x,int y,int scale,unsigned fg,unsigned bg,const char *fmt,...) {
    char buf[256]; va_list ap; va_start(ap,fmt); vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
    for(unsigned char *p=(unsigned char*)buf;*p && x<1820;p++) {
        unsigned ch=*p;
        if(ch==195 && p[1]) ch=64+*++p;
        const unsigned char *g=glyph[ch];
        for(int j=0;j<32;j++) for(int i=0;i<32;i++) {
            unsigned t=g[1+32*j+i];
            if(t) box(x+i*scale,y+j*scale,scale,scale,blend(fg,bg,t));
        }
        x+=g[0]*scale;
    }
}
static void thumbnail(int x,int y,int size,int idx) {
    if(!icons[idx]) {
        const char *initials[]={"JL","PS","OR","BB","PG","PL","SH","RS","OD","PA","WI","HL","EM","FD"};
        const unsigned palette[]={0x25587a,0x48467b,0x186c66,0x704468};
        unsigned tile=palette[idx%4];
        box(x,y,size,size,tile);label(x+size/2-21,y+size/2-16,1,INK,tile,"%s",initials[idx]);return;
    }
    for(int j=0;j<size;j++) for(int i=0;i<size;i++) {
        const unsigned char *p=icons[idx]+4*((j*512/size)*512+i*512/size);
        pixel(x+i,y+j,blend((p[0]<<16)|(p[1]<<8)|p[2],0x10243d,p[3]));
    }
}
static int cursor,grid=1,confirm,mode;
static char message[160]="EmuStore 0.4.0 es una versión previa. Solo se retiran imágenes verificadas.";
static const char *actions[]={"Instalar","Actualizar","Desinstalar"};
static void draw(Row *rows,int n) {
    box(0,0,1920,1080,NIGHT);
    label(94,60,2,INK,NIGHT,"HiddenKernel Stores");
    label(1470,83,1,MINT,NIGHT,"2.0   /   DESARROLLO");
    label(96,165,1,FADE,NIGHT,"CATÁLOGO   %02d      /      L1  R1     %s",n,actions[mode]);
    label(1250,165,1,MINT,NIGHT,"Página %d de %d",cursor/(grid?8:4)+1,(n+(grid?7:3))/(grid?8:4));
    int per=grid?8:4;
for(int i=cursor/per*per;i<n && i<(cursor/per+1)*per;i++) {
        int k=i%per,x=96+(grid?k%4*435:0),y=228+(grid?k/4*232:k*116);
        int w=grid?418:1720,h=grid?216:103,size=grid?106:76;
        unsigned bg=i==cursor?0x183553:0x10243d;
        Row *s=rows+i;
        box(x,y,w,h,bg);
        if(i==cursor) box(x,y,5,h,MINT);
        thumbnail(x+20,y+14,size,i);
        int tx=x+size+38;
        label(tx,y+15,1,INK,bg,"%s",s->history->app.name);
        label(tx,y+54,1,FADE,bg,"%s",*s->history->app.title_id?s->history->app.title_id:"Sin ID");
        label(grid?x+20:x+630,grid?y+145:y+33,1,MINT,bg,"%s",status(s));
        if(s->marked) label(x+w-65,y+57,1,MINT,bg,"[x]");
    }
    Row *s=rows+cursor;
    label(96,706,1,INK,NIGHT,"Instalada    %s",s->version>=0?s->history[s->version].tag:status(s));
    label(710,706,1,INK,NIGHT,"GitHub    %s",*latest?latest:"Sin verificar");
    label(1230,706,1,INK,NIGHT,"Revisada    %s",s->history->tag);
    label(96,751,1,FADE,NIGHT,"%s%s%s",s->copies>0?s->path:s->history->app.repository,
        s->copies>1?"    +    ":"",s->second);
    label(96,815,1,MINT,NIGHT,"%s",message);
    box(96,879,1720,2,0x254362);
    label(96,906,1,INK,NIGHT,"X  Aplicar a marcadas o actual      Cuadrado  Marcar      Triángulo  Vista      O  Salir");
    label(96,954,1,FADE,NIGHT,"Opciones  Revisar disco y GitHub       Cruceta  Mover       L2  Instalar compatibles       R2  Actualizar todas");
    if(confirm) {
        box(310,370,1300,274,0x213957);
        label(370,420,1,INK,0x213957,"Retirar %d aplicación(es) y conservar los archivos en una copia local.",confirm);
        label(370,528,1,MINT,0x213957,"X  Confirmar retirada             O  Cancelar");
    }
}
