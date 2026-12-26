#pragma once
#include "learn.h"

namespace isle {
using RGB=uint32_t;
constexpr RGB Automatic=0xffffffffu;
struct Palette {
  RGB Ink,Green,Base,Paper,Muted,Pale,Rule,Keypad,Coral,Amber,Sun,Track,Accent,OnAccent,Shadow;
};
constexpr Palette Day={0x142f3b,0x07675e,0xfaf8f1,0xfffefb,0x506a74,0xdceee5,0xd6e1de,
  0xe4ece9,0xb84520,0xffe8bc,0xf17341,0xd2e1dd,0x119789,0xffffff,0xa9cabe};
constexpr Palette Night={0xe7f3ef,0x68e1c4,0x0f1b25,0x192b37,0xacc6d0,0x193b40,0x324a57,
  0x101f29,0xff997c,0x60452a,0xffb872,0x3b5660,0x2abca4,0x082f32,0x0a1921};
enum Font { Body, Heavy, Title };
enum Icon { None, Audio, Mark, Book, Key, Next, Left, Tick, Gear, Xmark, Lamp, AgainIcon, DeleteKey, Headset, MicIcon, PhoneIcon, StopIcon, CenterIcon, LockIcon, UnlockIcon, UnknownIcon, SpeakIcon };
struct Hit { int x,y,w,h,id; };
struct Paint:Palette {
  bool night=false;
  Paint():Palette(Day){}
  void theme(bool b){night=b;static_cast<Palette&>(*this)=b?Night:Day;}
  const uint8_t *blob=nullptr;
  uint16_t *pixels=nullptr;
  bool swap=true;
  void (*photo)(Part,int,int,int,int)=nullptr;
  Hit hit[48];
  int nh=0;
  #ifdef ISLE_TEST
  int missing=0, escaped=0, narrow=0, smallest=100;
  #endif
  int action(int x,int y) const {
    for(int i=nh-1;i>=0;--i) {
      auto &b=hit[i];
      if(x>=b.x&&y>=b.y&&x<b.x+b.w&&y<b.y+b.h) return b.id;
    }
    return 0;
  }
  void zone(int x,int y,int w,int h,int id){if(id && nh<48) hit[nh++]={x,y,w,h,id};}
  uint16_t format(uint16_t c) const{return swap?uint16_t((c<<8)|(c>>8)):c;}
  uint16_t colour(RGB c) const {return format(((c>>8)&0xf800)|((c>>5)&2016)|((c>>3)&31));}
  void span(int x,int y,int w,uint16_t v) {
    if(y<0 || y>=720 || w<=0) return;
    int end=smaller(1280,x+w);
    for(int i=larger(x,0);i<end;++i) pixels[y*1280+i]=v;
  }
  // Evaluate only the few pixels crossed by the circular edge. The same
  // 4x4 subpixel grid handles tiny progress caps, photographs and large CTAs.
  static int corner(int r,int j,int i){
    int dx=r-j,dy=r-i,rr=r*r;
    if(dx*dx+dy*dy<=rr)return 16;
    if((dx-1)*(dx-1)+(dy-1)*(dy-1)>=rr)return 0;
    int n=0;
    for(int y=1;y<8;y+=2)for(int x=1;x<8;x+=2){
      int u=dx*8-x,v=dy*8-y;
      n+=u*u+v*v<rr*64;
    }
    return n;
  }
  void blend(int x,int y,uint16_t to,int coverage){
    if(unsigned(x)>=1280||unsigned(y)>=720||coverage<=0)return;
    auto &pixel=pixels[y*1280+x];
    if(coverage>=16){pixel=to;return;}
    int a=format(pixel),b=format(to),k=16-coverage;
    int r=((a>>11)*k+(b>>11)*coverage+8)>>4;
    int g=(((a>>5)&63)*k+((b>>5)&63)*coverage+8)>>4;
    int bl=((a&31)*k+(b&31)*coverage+8)>>4;
    pixel=format((r<<11)|(g<<5)|bl);
  }
  static RGB mix(RGB a,RGB b,int k){
    unsigned rb=(((a&0xff00ff)*(256-k)+(b&0xff00ff)*k+0x800080)>>8)&0xff00ff;
    return rb|((((a&0xff00)*(256-k)+(b&0xff00)*k+0x8000)>>8)&0xff00);
  }
  void rect(int x,int y,int w,int h,RGB c,int r=0,RGB bottom=Automatic) {
    if(w<=0||h<=0)return;
    r=larger(0,smaller(r,smaller(w/2,h/2)));
    const bool shade=bottom!=Automatic && bottom!=c && h>1;
    uint16_t solid=colour(c);
    for(int i=0;i<h;i++){
      auto v=shade?colour(mix(c,bottom,i*256/(h-1))):solid;
      int d=smaller(i,h-1-i),j=0;
      if(d<r)for(;j<r;j++){
        int a=corner(r,j,d);
        if(a==16)break;
        blend(x+j,y+i,v,a);
        blend(x+w-j-1,y+i,v,a);
      }
      span(x+j,y+i,w-2*j,v);
    }
  }
  void dot(int x,int y,int r,RGB c){rect(x-r,y-r,2*r,2*r,c,r);}
  void frame(int x,int y,int w,int h,int r,RGB fill=Automatic,RGB border=Automatic,int bw=2) {
    rect(x,y,w,h,border==Automatic?Rule:border,r);
    rect(x+bw,y+bw,w-2*bw,h-2*bw,fill==Automatic?Paper:fill,r-bw);
  }
  void image(Part part,int x,int y,int w,int h,int r,RGB bg,bool rightOnly=false) {
    photo(part,x,y,w,h);
    // Lower white-point glare without altering the files used in the course.
    if(night){
      for(int i=0;i<h;++i){
        auto row=pixels+(y+i)*1280+x;
        for(int j=0;j<w;++j){
          auto c=format(row[j]);
          row[j]=format(c-((c>>3)&0x18e3));
        }
      }
    }
    for(int i=0;i<r;++i)for(int j=0;j<r;++j){
      int a=16-corner(r,j,i);
      if(!a)break;
      auto v=colour(bg);
      if(!rightOnly){blend(x+j,y+i,v,a);blend(x+j,y+h-1-i,v,a);}
      blend(x+w-1-j,y+i,v,a);blend(x+w-1-j,y+h-1-i,v,a);
    }
  }
  static uint32_t next(const char *&p) {
    unsigned char a=*p++;
    if(a<128) return a;
    int n=a<224?1:(a<240?2:3);
    uint32_t cp=a&(127>>(n+1));
    for(int i=0;i<n && *p;i++) cp=(cp<<6)|(*p++&63);
    return cp;
  }
  const Glyph &glyph(uint32_t code,Font f) {
    const Glyph *g=f==Body?regular:(f==Heavy?bold:serif);
    int a=0,b=int((f==Body?sizeof regular:(f==Heavy?sizeof bold:sizeof serif))/sizeof(Glyph));
    while(a<b){
      int m=(a+b)/2;
      if(g[m].code==code) return g[m];
      if(g[m].code<code) a=m+1;
      else b=m;
    }
    if(active.extra && f!=Title){
      g=active.extra+(f==Heavy?active.glyphs:0);
      a=0;b=active.glyphs;
      while(a<b){
        int m=(a+b)/2;
        if(g[m].code==code)return g[m];
        if(g[m].code<code)a=m+1;else b=m;
      }
    }
    #ifdef ISLE_TEST
    if(missing++<4) fprintf(stderr,"missing U+%04x\n",unsigned(code));
    #endif
    return regular[31];
  }
  static int nominal(Font f){return f==Body?40:f==Heavy?56:84;}
  int width(const char *s,int sz,Font f=Body) {
    int v=0;
    while(*s) v+=glyph(next(s),f).advance;
    return (v*sz+nominal(f)/2)/nominal(f);
  }
  void paintGlyph(const Glyph &g,int x,int baseline,int sz,int ref,RGB fg) {
    int w=(g.w*sz+ref/2)/ref, h=(g.h*sz+ref/2)/ref;
    x+=g.x*sz/ref;
    int y=baseline+g.y*sz/ref;
    #ifdef ISLE_TEST
    if(x<0 || x+w>1280 || y<0 || y+h>720) ++escaped;
    #endif
    if(!g.w || !g.h || !w || !h) return;
    uint16_t target=colour(fg);
    const int dx=(g.w<<12)/w, dy=(g.h<<12)/h;
    int tr=(fg>>19)&31, tg=(fg>>10)&63, tb=(fg>>3)&31;
    const uint8_t *source=active.extra && uintptr_t(&g)>=uintptr_t(active.extra)
      && uintptr_t(&g)<uintptr_t(active.extra+2*active.glyphs)?active.raw:blob;
    for(int iy=0;iy<h;++iy) {
      if(y+iy<0 || y+iy>=720) continue;
      int fy=larger(0,iy*dy+dy/2-2048), by=(fy>>4)&255;
      const uint8_t *row=source+g.off+(fy>>12)*g.w;
      const uint8_t *under=(fy>>12)+1<g.h?row+g.w:row;
      for(int ix=0;ix<w;ix++){
        int fx=larger(0,ix*dx+dx/2-2048), bx=(fx>>4)&255;
        int left=fx>>12,right=smaller(left+1,g.w-1);
        int t=row[left]*(256-bx)+row[right]*bx;
        int b=under[left]*(256-bx)+under[right]*bx;
        int a=(t*(256-by)+b*by+32768)>>16;
        if(!a || x+ix<0 || x+ix>=1280) continue;
        auto &d=pixels[(y+iy)*1280+x+ix];
        if(a>=249){d=target;continue;}
        auto c=format(d);
        int k=255-a;
        int rr=(tr*a+(c>>11)*k+127)/255, gg=(tg*a+((c>>5)&63)*k+127)/255, bb=(tb*a+(c&31)*k+127)/255;
        d=format((rr<<11)|(gg<<5)|bb);
      }
    }
  }
  // Anchor is vertical centre. Alignment is -1 left, 0 centre, +1 right.
  int label(const char *s,int x,int y,int sz,RGB fg=Automatic,Font f=Body,int align=-1,int limit=1240) {
    if(fg==Automatic)fg=Ink;
    int ref=nominal(f), n=width(s,sz,f);
    if(n>limit){sz=larger(1,sz*limit/n);n=width(s,sz,f);}
    #ifdef ISLE_TEST
    if(*s){smallest=smaller(sz,smallest);if(sz<19) ++narrow;}
    #endif
    x-=align==0?n/2:(align==1?n:0);
    int pos=0;
    while(*s) {
      auto &g=glyph(next(s),f);
      paintGlyph(g,x+(pos*sz+ref/2)/ref,y+sz*36/100,sz,ref,fg);
      pos+=g.advance;
    }
    return n;
  }
  // Packed, prematched assets shared by all four books and the browser.
  void tile(int index,int cx,int cy,RGB ink=0) {
    const Tile &a=tiles[index];
    int x=cx-a.w/2, y=cy-a.h/2;
    if(x<0||y<0||x+a.w>1280||y+a.h>720){
#ifdef ISLE_TEST
      ++escaped;
#endif
      return;
    }
    const uint8_t *src=blob+a.pos;
    uint16_t tint=format(colour(ink));
    for(int j=0;j<a.h;++j){
      uint16_t *dest=pixels+(y+j)*1280+x;
      for(int i=0;i<a.w;++i,src+=3){
        int alpha=src[2];
        if(alpha<3)continue;
        uint16_t c=ink?tint:uint16_t(src[0]|(src[1]<<8));
        if(alpha>252){dest[i]=format(c);continue;}
        int d=format(dest[i]),k=255-alpha;
        int r=(((c>>11)*alpha+(d>>11)*k)+127)/255;
        int g=((((c>>5)&63)*alpha+((d>>5)&63)*k)+127)/255;
        int b=(((c&31)*alpha+(d&31)*k)+127)/255;
        dest[i]=format((r<<11)|(g<<5)|b);
      }
    }
  }
  // Pre-scaled variants are indexed separately to keep the old tile IDs stable.
  void sticker(int slot,int cx,int cy,int size){
    if(unsigned(slot)<sizeof(stickerRanges)/sizeof(stickerRanges[0])){
      const auto &group=stickerRanges[slot];
      for(int id=group[0];id<group[0]+group[1];++id){
        const auto &a=tiles[id];
        if(larger(a.w,a.h)==size){tile(id,cx,cy);return;}
      }
    }
#ifdef ISLE_TEST
    ++missing;
#endif
  }
  void logo(int x,int y){tile(0,x,y);}
  void icon(Icon kind,int x,int y,RGB c,RGB bg){
    static const uint8_t icons[]={0,4,13,1,3,9,8,10,5,11,6,7,12,14};
    static_assert(sizeof(icons)==Headset+1,"Update the control sprite mapping");
    if(kind==None)return;
    if(kind==Left){sticker(37,x,y,44);return;}
    if(kind==CenterIcon){sticker(32,x,y,48);return;}
    if(kind==LockIcon){sticker(33,x,y,42);return;}
    if(kind==UnlockIcon){sticker(34,x,y,48);return;}
    if(kind==UnknownIcon){sticker(35,x,y,46);return;}
    if(kind==SpeakIcon){sticker(36,x,y,48);return;}
    if(kind==MicIcon){sticker(16,x,y,40);return;}
    if(kind==PhoneIcon){sticker(14,x,y,42);return;}
    if(kind==StopIcon){rect(x-13,y-13,26,26,Coral,7);return;}
    int id=kind==Mark && c==Coral ? 2:icons[kind];
    bool mono=kind==Left||kind==Next||kind==Tick||kind==Gear||kind==Audio||kind==AgainIcon||(kind==Mark && c!=Coral);
    tile(id,x,y,bg==Rule?mix(Muted,Rule,84):bg==Green?OnAccent:night && mono?c:0);
  }
  void bookCover(int slot,int x,int y,RGB shadow){
    rect(x+3,y+5,128,180,night?Shadow:shadow,4);
    frame(x-1,y-1,130,182,3,Paper,night?Rule:0xc7d6ce,1);
    tile(48+slot,x+64,y+90);
  }
  void button(int id,int x,int y,int w,int h,const char *s,Icon ico=None,int style=0,int sz=30){
    RGB bg=style==0?Green:style==1?Paper:style==2?Pale:style==3?Base:Rule;
    RGB fg=style==0?OnAccent:style==1?Ink:style==2?Green:Muted;
    if(style==1)frame(x,y,w,h,20);else rect(x,y,w,h,bg,20);
    int a=ico!=None && *s?54:0, avail=w-a-18;
    int cx=x+w/2, cy=y+h/2;
    int t=smaller(avail,width(s,sz,Heavy));
    const int side=ico==Next?-1:1;
    if(ico!=None) icon(ico,cx-side*t/2,cy,style==1?Green:fg,bg);
    if(*s)label(s,cx+side*a/2,cy,sz,fg,Heavy,0,avail);
    zone(x,y,w,h,id);
  }
};
}
