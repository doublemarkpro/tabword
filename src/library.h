#pragma once
#include "catalog.h"
#include <stddef.h>
#include <string.h>
namespace isle {
// All books share the same maximum record capacity. The actual card count
// and unit boundaries are read from each validated WSI2 package.
constexpr const char *BaseNos[]={"Unit 1","Unit 2","Unit 3","Unit 4","Unit 5","Unit 6","Unit 7","Unit 8"};
constexpr const char *Titles[]={"动物朋友","美味餐桌","城市出行","校园生活"};
constexpr const char *BookIds[]={"3a","3b","4a","4b"};
constexpr int TotalBooks=4, MaxUnits=Lessons, AudioLimit=128000;
struct BookView {
  int id=0, count=0, lessons=0;
  const int *starts=nullptr,*lengths=nullptr;
  const char *const *names=nullptr;
  const Card *rows=nullptr;
  const uint8_t *raw=nullptr;
  const Glyph *extra=nullptr;
  int glyphs=0;
  uint32_t bytes=BookBytes, layout=0;
  const char *tab(int u)const{return BaseNos[u];}
  const char *number(int u) const {return BaseNos[u];}
};
inline BookView active;
constexpr uint32_t PackMagic=0x32495357u, PackLimit=12*1024*1024;
struct PackHeader {
  uint32_t magic,id,bytes,crc,count,lessons,glyphs,layout;
  bool plausible(int slot, size_t length) const {
    return slot>=0 && slot<TotalBooks && magic==PackMagic && id==unsigned(slot)
      && length==bytes && bytes>=sizeof(PackHeader) && bytes<=PackLimit
      && count>=4 && count<=Count && lessons>=1 && lessons<=unsigned(slot?6:8) && glyphs<=2200;
  }
};
struct DiskRow {
  uint32_t text[6];
  Part picture,word,sentence;
  uint8_t unit,group,related,visual;
};
static_assert(sizeof(PackHeader)==32 && sizeof(DiskRow)==52 && sizeof(Glyph)==20,"Pack ABI");
// A checkpoint contains per-unit cursors. Keep just enough of each card's
// index to check these without loading another book or changing active.
struct BookOutline {
  uint32_t layout=0;
  uint8_t lessons=0,lengths[MaxUnits]={};
  template<class File> bool read(File &f,const PackHeader &h){
    static_assert(Count<=255,"BookOutline length capacity");
    *this={};
    if(!h.plausible(h.id,f.size()) || h.lessons>MaxUnits ||
       sizeof(h)+4*h.lessons+sizeof(DiskRow)*h.count+2*sizeof(Glyph)*h.glyphs>=h.bytes)return false;
    uint32_t titles[MaxUnits];
    if(f.read((uint8_t*)titles,4*h.lessons)!=4*h.lessons)return false;
    DiskRow rows[16];
    int last=-1;
    for(unsigned i=0;i<h.count;){
      unsigned n=h.count-i<16?h.count-i:16;
      if(f.read((uint8_t*)rows,n*sizeof(DiskRow))!=n*sizeof(DiskRow))return false;
      for(unsigned j=0;j<n;j++){
        int u=rows[j].unit;
        if(u>=int(h.lessons)||u<last||u>last+1)return false;
        ++lengths[u];last=u;
      }
      i+=n;
    }
    if(last+1!=int(h.lessons))return false;
    layout=h.layout;lessons=h.lessons;
    return true;
  }
};
struct LibraryStatus {
  int counts[TotalBooks]={};
  int failed=-1;
  bool mounted=false;
  int studied[TotalBooks]={-1,-1,-1,-1};
  BookOutline outline[TotalBooks]={};
};
inline LibraryStatus library;
struct PackIndex {
  BookView view;
  Card row[Count];
  int begin[Lessons],length[Lessons];
  const char *name[Lessons];
  // Called only after checking header, length and the CRC of the entire payload.
  bool parse(const uint8_t *data,size_t bytes,int slot) {
    if(!data || bytes<sizeof(PackHeader)) return false;
    const auto &h=*reinterpret_cast<const PackHeader*>(data);
    if(!h.plausible(slot,bytes))return false;
    size_t minData=sizeof(h)+4*h.lessons+sizeof(DiskRow)*h.count+2*sizeof(Glyph)*h.glyphs;
    if(minData>=bytes)return false;
    auto title=reinterpret_cast<const uint32_t*>(data+sizeof(h));
    auto disk=reinterpret_cast<const DiskRow*>(title+h.lessons);
    auto glyph=reinterpret_cast<const Glyph*>(disk+h.count);
    auto text=[&](uint32_t p,int max,bool ascii)->const char* {
      if(p<minData || p>=bytes || !data[p])return nullptr;
      for(int j=0;j<=max && p+j<bytes;j++) {
        if(!data[p+j])return reinterpret_cast<const char*>(data+p);
        if(data[p+j]<32 || (ascii && data[p+j]>126))return nullptr;
      }
      return nullptr;
    };
    auto valid=[&](Part a){return a.offset>=minData && a.offset<bytes && a.size<=bytes-a.offset && a.size>80;};
    for(unsigned u=0;u<h.lessons;u++) {
      name[u]=text(title[u],60,false); if(!name[u])return false;
      length[u]=0;begin[u]=0;
    }
    int last=-1, pictures=0;
    for(unsigned i=0;i<h.count;i++){
      const auto &d=disk[i];
      if(d.unit>=h.lessons || d.unit<last || d.unit>last+1 || d.visual>1)return false;
      if(last!=d.unit){last=d.unit;begin[last]=i;}
      length[last]++;
      const char *str[6];
      for(int j=0;j<6;j++){
        str[j]=text(d.text[j],j==0?30:j==4?62:150,j==0||j==4);
        if(!str[j])return false;
      }
      if(!valid(d.picture)||!valid(d.word)||!valid(d.sentence) ||
         d.word.size>AudioLimit/2 || d.sentence.size>AudioLimit/2 ||
         data[d.picture.offset]!=255 || data[d.picture.offset+1]!=216)return false;
      row[i]={str[0],str[1],str[2],str[3],str[4],str[5],d.picture,d.word,d.sentence,
              d.unit,d.group,d.related,bool(d.visual)};
      pictures+=d.visual;
    }
    if(last+1!=int(h.lessons) || (pictures && pictures<4))return false;
    for(unsigned i=0;i<2*h.glyphs;i++){
      auto &g=glyph[i];
      if(g.w<0 || g.h<0 || g.w>128 || g.h>128 || g.advance<0 || g.advance>128 ||
         g.off<minData || g.off>bytes || unsigned(g.w*g.h)>bytes-g.off ||
         (i!=0 && i!=h.glyphs && g.code<=glyph[i-1].code))return false;
    }
    view={slot,int(h.count),int(h.lessons),begin,length,name,row,data,glyph,int(h.glyphs),h.bytes,h.layout};
    return true;
  }
};
}
