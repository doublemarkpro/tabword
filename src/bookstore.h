#pragma once
#include <SPI.h>
#include <SD.h>
#include <esp_rom_crc.h>
#include <esp_heap_caps.h>
#include "library.h"
#include "book_progress.h"
namespace isle {
struct Storage {
  PackIndex *index=nullptr;
  uint8_t *buffer=nullptr;
  static uint8_t* allocate(size_t n){
    return static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  }
  static void path(char *out,int slot,const char *suffix="wib"){
    snprintf(out,48,"/WordIsle/books/%s.%s",BookIds[slot],suffix);
  }
  static uint32_t crc(const uint8_t *p,size_t n){return esp_rom_crc32_le(0,p,n);}
  void scan(bool restart=false,void (*report)(int)=nullptr){
    if(report)report(0);
    if(restart && library.mounted){SD.end();library.mounted=false;}
    if(!library.mounted){
      SPI.begin(43,39,44,42);
      library.mounted=SD.begin(42,SPI,20000000,"/sd",5,false);
    }
    library.failed=-1;
    for(int i=0;i<TotalBooks;i++){
      if(i && report)report(100*i/TotalBooks);
      library.counts[i]=0;library.studied[i]=-1;library.outline[i]={};
      if(!library.mounted)continue;
      char file[48];path(file,i);
      if(!SD.exists(file)){path(file,i,"bak");if(!SD.exists(file))continue;}
      File f=SD.open(file,FILE_READ);
      PackHeader h{};
      if(f && f.read((uint8_t*)&h,sizeof h)==sizeof h && h.plausible(i,f.size())){
        library.counts[i]=h.count;
        // Read only the compact row table. Failure leaves the overview
        // unknown. The full book still has to pass valid() on load.
        library.outline[i].read(f,h);
      }else library.failed=i;
    }
    if(report && library.mounted)report(100);
  }
  static bool readAll(File &f,uint8_t *dst,size_t n,BookProgress *meter=nullptr){
    const size_t total=n;
    while(n){
      size_t step=n<32768?n:32768;
      if(f.read(dst,step)!=step)return false;
      n-=step;dst+=step;
      if(meter)meter->bytesRead(total-n,total,millis());
      yield();
    }
    return true;
  }
  bool valid(const uint8_t *b,size_t n,int slot,PackIndex &idx){
    if(!b || n<sizeof(PackHeader))return false;
    const auto &h=*reinterpret_cast<const PackHeader*>(b);
    return h.plausible(slot,n) && h.crc==crc(b+16,n-16) && idx.parse(b,n,slot);
  }
  bool load(int slot,bool force=false,void (*report)(int percent)=nullptr){
    if(slot<0||slot>=TotalBooks)return false;
    if(slot==active.id && !force && active.raw)return true;
    BookProgress meter(report);
    // Keep the running volume at a fixed address. Alternating differently
    // sized allocations around the long-lived audio and Wi-Fi buffers used
    // to split PSRAM into holes smaller than 3b, even with 20 MB free.
    uint8_t *next=nullptr;PackIndex *info=nullptr;
    size_t size=0;
    {
      if(!library.mounted)return false;
      char file[48];path(file,slot);
      if(!SD.exists(file))path(file,slot,"bak");
      File f=SD.open(file,FILE_READ);
      size=f?f.size():0;
      if(size>=sizeof(PackHeader)&&size<=PackLimit){
        next=allocate(buffer?size:PackLimit);
        info=new(std::nothrow) PackIndex;
      }
      const bool complete=next && info && readAll(f,next,size,report?&meter:nullptr);
      if(complete)meter.checking();
      if(!complete||!valid(next,size,slot,*info)){
        Serial.printf("Course read failed slot=%d bytes=%u alloc=%d index=%d largest=%u\n",
          slot,unsigned(size),next!=nullptr,info!=nullptr,unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));
        free(next);delete info;library.failed=slot;library.counts[slot]=0;
        return false;
      }
    }
    meter.validated();
    if(buffer){
      // The card read, CRC and structural checks all complete before touching
      // the active volume. Keep BOTH persistent allocations in their original
      // places. Retaining the scratch index after freeing the staged book
      // can split a 16 MB block into two pieces too small to open 3b.
      memcpy(buffer,next,size);
      free(next);
      delete info;
      if(!index->parse(buffer,size,slot)){
        active=BookView{};
        library.failed=slot;library.counts[slot]=0;return false;
      }
    }else{
      buffer=next;
      index=info;
    }
    active=index->view;
    return true;
  }
  // Never replace an unrelated file. A power loss between the two renames
  // leaves the last validated version at .bak, read by scan() and load().
  static bool ours(const char *name,int slot){
    File f=SD.open(name,FILE_READ);PackHeader h{};
    return f && f.read((uint8_t*)&h,sizeof h)==sizeof h && h.magic==PackMagic && h.id==uint32_t(slot);
  }
  const char *install(int slot,uint8_t *bytes,size_t len,void (*report)(int)=nullptr){
    if(!library.mounted||slot<0||slot>=TotalBooks)return "CARD";
    PackIndex *test=new(std::nothrow) PackIndex;
    bool passed=test && valid(bytes,len,slot,*test);
    delete test;if(!passed)return "PACK";
    if((!SD.exists("/WordIsle")&&!SD.mkdir("/WordIsle")) ||
      (!SD.exists("/WordIsle/books")&&!SD.mkdir("/WordIsle/books")))return "DIRECTORY";
    char dst[48],tmp[48],bak[48];
    path(dst,slot);path(tmp,slot,"new");path(bak,slot,"bak");
    for(auto p:{dst,tmp,bak})if(SD.exists(p)&&!ours(p,slot))return "NAME_IN_USE";
    if(SD.exists(tmp)&&!SD.remove(tmp))return "OLD_TEMP";
    File f=SD.open(tmp,FILE_WRITE);
    if(!f)return "CREATE";
    int shown=70;
    for(size_t pos=0;pos<len;){
      size_t n=len-pos<32768?len-pos:32768;
      if(f.write(bytes+pos,n)!=n){f.close();SD.remove(tmp);return "WRITE";}
      pos+=n;yield();
      int pct=70+18*pos/len;if(report && pct>=shown+3){shown=pct;report(pct);}
    }
    f.flush();f.close();
    File check=SD.open(tmp,FILE_READ);
    uint8_t *scratch=allocate(32768);
    bool ok=check && check.size()==len && scratch;
    for(size_t pos=0;ok && pos<len;){
      size_t n=len-pos<32768?len-pos:32768;
      ok=readAll(check,scratch,n) && !memcmp(scratch,bytes+pos,n);
      pos+=n;
      int pct=88+11*pos/len;if(report && pct>=shown+3){shown=pct;report(pct);}
    }
    check.close();free(scratch);
    if(!ok){SD.remove(tmp);return "READBACK";}
    if(SD.exists(dst)){
      if(SD.exists(bak)&&!SD.remove(bak))return "BACKUP";
      if(!SD.rename(dst,bak))return "RENAME";
    }
    if(!SD.rename(tmp,dst)){
      if(SD.exists(bak))SD.rename(bak,dst);
      return "COMMIT";
    }
    scan();if(report)report(100);
    return nullptr;
  }
};
}
