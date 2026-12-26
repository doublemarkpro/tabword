// Run from the project root. Reads only the four sample pack indices. The checkpoint
// card, NVS and clock are in-memory test doubles, and no save is ever written.
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/learn.h"
static int checks;
#define CHECK(x) do{ ++checks; if(!(x)){ \
  fprintf(stderr,"overview line %d: %s\n",__LINE__,#x);exit(1); \
} }while(0)

struct File {
  const void *data=nullptr;
  size_t bytes=0;
  bool shortRead=false;
  operator bool()const{return data!=nullptr;}
  size_t size()const{return bytes;}
  size_t read(uint8_t *out,size_t n){
    if(!data||shortRead||n>bytes)return 0;
    memcpy(out,data,n);return n;
  }
  size_t write(const uint8_t*,size_t){abort();}
  void flush(){abort();}
  void close(){}
};
enum {FILE_READ,FILE_WRITE};
struct {
  char paths[2*isle::TotalBooks][86]={};
  File files[2*isle::TotalBooks];
  int calls=0,reads=0;
  int find(const char *name){
    ++calls;
    for(int i=0;i<2*isle::TotalBooks;i++)if(!strcmp(paths[i],name))return i;
    return -1;
  }
  bool exists(const char *name){return find(name)>=0;}
  File open(const char *name,int mode){
    if(mode!=FILE_READ)abort();
    ++reads;
    int i=find(name);return i<0?File{}:files[i];
  }
  bool mkdir(const char*){abort();}
} SD;
static bool oom;
namespace isle {
struct Storage {
  static uint8_t *allocate(size_t n){return oom?nullptr:(uint8_t*)malloc(n);}
  static bool readAll(File &f,uint8_t *out,size_t n){return f.read(out,n)==n;}
  static uint32_t crc(const uint8_t *p,size_t n){
    uint32_t c=~0u;
    while(n--){
      c^=*p++;
      for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    return ~c;
  }
};
}
isle::Study study;
bool trial=false,nvs=true,lessonStored=true;
struct {bool failed=false;int value=0;} options;
struct {
  char key[16]={};
  int lookups=0;
  bool isKey(const char *name){
    CHECK(nvs && !trial && study.profile==0);
    ++lookups;
    return !strcmp(key,name);
  }
  size_t putBytes(const char*,const void*,size_t){abort();}
} progress;
const char *progressKey="test";
uint32_t millis(){return 0;}
void applyOptions(int){abort();}
#include "../src/history3.h"

struct IndexReader {
  FILE *file;size_t bytes;
  size_t size()const{return bytes;}
  size_t read(uint8_t *out,size_t n){return fread(out,1,n,file);}
};
static void loadOutlines(){
  using namespace isle;
  library.mounted=true;
  for(int i=0;i<TotalBooks;i++){
    CHECK(library.studied[i]==-1);
    char path[64];snprintf(path,sizeof path,"books/%s.wib",BookIds[i]);
    FILE *file=fopen(path,"rb");
    CHECK(file!=nullptr);
    fseek(file,0,SEEK_END);IndexReader f{file,size_t(ftell(file))};rewind(file);
    PackHeader h{};
    CHECK(f.read((uint8_t*)&h,sizeof h)==sizeof h && h.plausible(i,f.size()));
    CHECK(h.count==12&&h.lessons==2);
    library.counts[i]=h.count;
    auto &o=library.outline[i];
    CHECK(o.read(f,h)&&o.lessons==h.lessons&&o.layout==h.layout);
    int words=0;for(int n:o.lengths)words+=n;
    CHECK(words==int(h.count)&&o.lengths[0]==6&&o.lengths[1]==6);
    CHECK(ftell(file)==long(sizeof(h)+4*h.lessons+sizeof(DiskRow)*h.count));
    BookOutline torn=o;
    fseek(file,-16,SEEK_END);
    CHECK(!torn.read(f,h)&&!torn.lessons);
    fclose(file);
  }
}
static Checkpoint saves[2*isle::TotalBooks];
static Checkpoint &make(int i,int gen,int seen){
  const int book=i/2;
  auto &s=saves[i];
  s=Checkpoint{};
  s.person=study.profile;s.slot=book;s.generation=gen;
  s.layout=isle::library.outline[book].layout;
  for(int k=0;k<seen;k++)s.p.rec[k].seen=true;
  s.crc=s.hash();
  History3::filename(SD.paths[i],study.profile,book,s.layout,(i&1)?'b':'a');
  SD.files[i]={&s,sizeof(s)};
  return s;
}
static void expect(int a,int b,int c,int d){
  history3.overview();
  auto &r=isle::library.studied;
  CHECK(r[0]==a && r[1]==b && r[2]==c && r[3]==d);
}
int main(){
  using namespace isle;
  loadOutlines();
  active.raw=(const uint8_t*)"live";active.id=0;
  study.profile=2;study.p.rec[11].seen=true;study.stats.stars=93;
  history3.seq=6;history3.pending=true;history3.last=222;
  Checkpoint original;original.generation=13;history3.buf=&original;
  strcpy(history3.path,"pending");
  make(0,1,5);make(1,2,6);
  make(2,2,9);make(3,1,11);
  make(4,3,2);make(5,3,3); // Same generation: b wins, as in load().
  make(6,1,0);make(7,2,Count);
  int n=library.counts[3];
  expect(-1,9,3,n);CHECK(SD.reads==6);
  saves[7].crc^=1;
  expect(-1,9,3,0); // A valid zero is distinct from unknown.
  saves[6].person=1;saves[6].crc=saves[6].hash();
  saves[5].slot=3;saves[5].crc=saves[5].hash();
  saves[2].layout^=1;saves[2].crc=saves[2].hash();
  expect(-1,11,2,-1);
  saves[3].p.drill[0]=library.outline[1].lengths[0];saves[3].crc=saves[3].hash();
  saves[4].stats.words[0].last[31]=1;saves[4].crc=saves[4].hash();
  expect(-1,-1,-1,-1);
  active.id=3;
  SD.files[1].shortRead=true;
  expect(5,-1,-1,-1);
  --SD.files[0].bytes;
  expect(-1,-1,-1,-1);
  make(0,5,8);study.profile=0;
  expect(0,0,0,-1); // A new pupil has no files yet.
  for(int i=0;i<3;++i){
    snprintf(progress.key,sizeof progress.key,"%s%08lx",BookIds[i],
             (unsigned long)library.outline[i].layout);
    expect(i==0?-1:0,i==1?-1:0,i==2?-1:0,-1);
  }
  int calls=progress.lookups;
  nvs=false;expect(0,0,0,-1);nvs=true;
  study.profile=1;expect(0,0,0,-1);
  CHECK(progress.lookups==calls);
  study.profile=0;
  library.outline[2].layout^=1;
  expect(0,0,0,-1); // Another edition does not inherit this NVS key.
  library.outline[2].layout^=1;
  study.profile=2;expect(8,-1,-1,-1);
  auto &alt=make(1,6,12);
  alt.p.unit=2;alt.crc=alt.hash(); // invalid unit, use the older valid checkpoint
  expect(8,-1,-1,-1);
  alt.p.unit=1;alt.p.setCursor(true,1,6);alt.crc=alt.hash();
  expect(8,-1,-1,-1);
  alt.p.setCursor(true,1,5);alt.crc=alt.hash();
  expect(12,-1,-1,-1);
  study.profile=0;
  auto &stored=make(4,1,7);
  expect(0,0,7,-1); // Valid SD data wins over an older NVS record.
  stored.crc^=1;
  expect(0,0,-1,-1);
  study.profile=2;
  int old=SD.calls;
  trial=true;expect(-1,-1,-1,-1);
  trial=false;library.mounted=false;expect(-1,-1,-1,-1);
  library.mounted=true;oom=true;expect(-1,-1,-1,-1);
  CHECK(SD.calls==old);
  CHECK(history3.pending&&history3.seq==6&&history3.last==222);
  CHECK(!strcmp(history3.path,"pending")&&history3.buf==&original&&original.generation==13);
  CHECK(active.id==3&&study.profile==2&&study.stats.stars==93&&study.p.rec[11].seen);
  printf("PASS overview: %d checks, %u bytes per checkpoint\n",checks,unsigned(sizeof(Checkpoint)));
}
