// The real checkpoint and reset adapters, backed by RAM only. No device,
// filesystem, clock or credentials are needed for these fault injections.
#include <map>
#include <new>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/learn.h"

static unsigned checks;
#define CHECK(x) do { ++checks; if(!(x)){ \
  fprintf(stderr,"reset storage line %d: %s\n",__LINE__,#x);exit(1); \
} } while(0)

using Bytes=std::vector<uint8_t>;
enum {FILE_READ,FILE_WRITE};
enum Fault {Normal,ShortWrite,BadReadback,RenameFailure};
static Fault fault=Normal;
struct File {
  Bytes *data=nullptr;
  bool staging=false;
  operator bool()const{return data!=nullptr;}
  size_t size()const{return data?data->size():0;}
  size_t read(uint8_t *out,size_t n){
    if(!data||n>size())return 0;
    memcpy(out,data->data(),n);
    if(staging&&fault==BadReadback&&n>8)out[n-1]^=1;
    return n;
  }
  size_t write(const uint8_t *in,size_t n){
    CHECK(data&&n>8);
    if(staging&&fault==ShortWrite)n/=2;
    data->assign(in,in+n);
    return n;
  }
  void flush(){}
  void close(){data=nullptr;}
};
struct {
  std::map<std::string,Bytes> files;
  unsigned calls=0,renames=0;
  bool exists(const char *p){++calls;return files.count(p)!=0;}
  bool mkdir(const char *p){++calls;files[p]={};return true;}
  File open(const char *p,int mode){
    ++calls;
    if(mode==FILE_READ&&!files.count(p))return {};
    if(mode==FILE_WRITE)files[p].clear();
    return File{&files.at(p),strstr(p,"-t.sav")||strstr(p,"-u.sav")};
  }
  bool remove(const char *p){++calls;return files.erase(p)!=0;}
  bool rename(const char *from,const char *to){
    ++calls;
    if(fault==RenameFailure||!files.count(from)||files.count(to))return false;
    files[to]=files.at(from);
    files.erase(from);
    ++renames;
    return true;
  }
} SD;
namespace isle {
struct Storage {
  static uint8_t *allocate(size_t n){return (uint8_t*)malloc(n);}
  static bool readAll(File &f,uint8_t *out,size_t n){return f.read(out,n)==n;}
  static uint32_t crc(const uint8_t *p,size_t n){
    uint32_t c=~0u;
    while(n--){
      c^=*p++;
      for(int i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    return ~c;
  }
};
}
isle::Study study;
bool trial=false,nvs=true,lessonStored=true;
struct {bool failed=false;int value=0;} options;
const char *progressKey="sample";
struct {
  unsigned writes=0;
  isle::Progress latest;
  bool isKey(const char *key)const{return writes && !strcmp(key,progressKey);}
  size_t putBytes(const char *key,const void *bytes,size_t n){
    CHECK(!trial&&!study.profile&&n==sizeof(latest)&&!strcmp(key,progressKey));
    CHECK(SD.renames>writes); // The new checkpoint must already be durable.
    ++writes;memcpy(&latest,bytes,n);
    return n;
  }
} progress;
uint32_t millis(){return 1234;}
void applyOptions(int){}
bool familyFlushTime(){return true;}
#include "../src/history3.h"
#include "../src/reset_store.h"

using namespace isle;
static std::string path(char suffix,int who=0,int book=0){
  char name[86];History3::filename(name,who,book,active.layout,suffix);
  return name;
}
static void selectScope(int action){
  if(study.confirm||study.notice)study.tap(Study::ResetConfirmation);
  study.tap(action);
  CHECK(study.page==ProgressHub&&study.confirm==action);
}
static void commit(bool expected){
  int action=study.confirm;
  bool ok=resetStore.commit();
  CHECK(ok==expected);
  study.finishClear(action,ok);
}
// Check all actual fields. Some host ABIs leave padding before rec and
// after its last element; copying Progress may leave those bytes untouched.
static bool equalProgress(const Progress &a,const Progress &b){
  return a.version==b.version&&a.unit==b.unit&&a.volume==b.volume&&a.light==b.light&&
    a.automatic==b.automatic&&a.chinese==b.chinese&&
    !memcmp(a.lesson,b.lesson,sizeof a.lesson)&&!memcmp(a.drill,b.drill,sizeof a.drill)&&
    !memcmp(a.rec,b.rec,sizeof a.rec);
}
static void assertLatest(){
  CHECK(history3.seq&&!history3.pending);
  CHECK(history3.read(study.profile,history3.seq&1?'a':'b'));
  CHECK(history3.buf->generation==history3.seq);
  CHECK(equalProgress(history3.buf->p,study.p));
  CHECK(!memcmp(&history3.buf->stats,&study.stats,sizeof study.stats));
}
static void failCommit(Fault problem){
  const auto before=study.p;
  const auto oldStats=study.stats;
  const auto writes=progress.writes,seq=history3.seq;
  const bool undo=study.confirm==Study::UndoClear;
  fault=problem;
  commit(false);
  fault=Normal;
  CHECK(study.undoOffered()==undo);
  CHECK(history3.seq==seq&&progress.writes==writes);
  CHECK(equalProgress(study.p,before));
  CHECK(!memcmp(&study.stats,&oldStats,sizeof oldStats));
  assertLatest();
}
int main(){
  library.mounted=true;
  static const int starts[]={0,6}, lengths[]={6,6};
  active.raw=(const uint8_t*)"test";
  active.id=0;active.count=12;active.lessons=2;
  active.starts=starts;active.lengths=lengths;
  active.layout=0x1234abcd;
  study.page=Options;
  study.p.unit=1;
  study.p.rec[0].seen=true;
  study.p.rec[active.starts[1]].seen=study.p.rec[active.starts[1]].saved=true;
  study.p.setCursor(true,1,3);
  history3.load();
  CHECK(history3.seq==0&&history3.pending);
  study.stats.words[active.starts[1]].errors=4;
  study.stats.stars=91;
  CHECK(history3.flush(true));
  CHECK(history3.seq==1);
  assertLatest();
  CHECK(history3.save('m'));
  const auto original=study.p;
  const auto oldStats=study.stats;
  const auto originalFile=SD.files.at(path('a'));
  const auto backup=SD.files.at(path('m'));
  const Bytes other={1,2,3,4};
  SD.files[path('a',1)]=other;
  SD.files[path('b',0,1)]=other;
  study.tap(Study::ManageProgress);
  for(auto f:{ShortWrite,BadReadback,RenameFailure}){
    selectScope(Study::ClearUnit+1);
    failCommit(f);
    CHECK(SD.files.at(path('a'))==originalFile);
  }
  selectScope(Study::ClearUnit+1);
  commit(true);
  CHECK(history3.seq==2&&study.undoOffered());
  CHECK(SD.files.at(path('a'))==originalFile&&!SD.files.count(path('t')));
  CHECK(study.seen(0)==1&&study.seen(1)==0&&study.p.cursor(true,1)==0);
  CHECK(study.stats.words[active.starts[1]].errors==0&&study.stats.stars==91);
  CHECK(study.p.rec[active.starts[1]].saved);
  CHECK(progress.writes==1&&equalProgress(progress.latest,study.p));
  assertLatest();
  const auto cleared=SD.files.at(path('b'));
  const auto accesses=SD.calls;
  study.profile=1;CHECK(!resetStore.commit());study.profile=0;
  active.id=1;CHECK(!resetStore.commit());active.id=0;
  ++active.layout;CHECK(!resetStore.commit());--active.layout;
  trial=true;CHECK(!resetStore.commit());trial=false;
  CHECK(SD.calls==accesses&&study.undoOffered());
  // A torn primary stage and an unrelated spare must both survive.
  const Bytes fragment(originalFile.begin(),originalFile.begin()+12);
  SD.files[path('t')]=fragment;
  SD.files[path('u')]=other;
  failCommit(Normal);
  CHECK(SD.files.at(path('t'))==fragment&&SD.files.at(path('u'))==other);
  SD.files.erase(path('u'));
  failCommit(ShortWrite);
  failCommit(BadReadback);
  failCommit(RenameFailure);
  CHECK(SD.files.at(path('b'))==cleared);
  commit(true);
  CHECK(SD.files.at(path('t'))==fragment&&!SD.files.count(path('u')));
  CHECK(!study.undoOffered()&&progress.writes==2&&history3.seq==3);
  CHECK(equalProgress(progress.latest,original));
  CHECK(SD.files.at(path('b'))==cleared);
  resetStore.discard();
  study.p=Progress{};
  history3.load();
  CHECK(equalProgress(study.p,original));
  CHECK(!memcmp(&study.stats,&oldStats,sizeof oldStats));
  assertLatest();

  // A trial clear + undo should work even with no card or NVS available.
  const auto calls=SD.calls;
  trial=true;nvs=false;library.mounted=false;
  selectScope(Study::ClearBook);
  commit(true);
  CHECK(!study.seen(0)&&!study.seen(1)&&study.p.unit==0&&study.undoOffered());
  commit(true);
  CHECK(equalProgress(study.p,original));
  CHECK(!memcmp(&study.stats,&oldStats,sizeof oldStats));
  resetStore.discard();
  CHECK(SD.calls==calls&&progress.writes==2&&history3.seq==3);
  trial=false;nvs=true;library.mounted=true;
  selectScope(Study::ClearBook);
  commit(true);
  CHECK(study.p.unit==0&&!study.canClear(Study::ClearBook));
  CHECK(history3.seq==4&&progress.writes==3);
  assertLatest();
  resetStore.discard();
  CHECK(!resetStore.commit());
  history3.load();
  CHECK(!study.canClear(Study::ClearBook)&&study.p.rec[active.starts[1]].saved);
  // A new pupil has no checkpoint yet. The pending session must be saved
  // before staging a clear, and must never write the first pupil's NVS key.
  const auto pupil0=SD.files.at(path('b'));
  study.profile=2;
  study.p=original;
  history3.load();
  CHECK(history3.pending&&!history3.seq);
  selectScope(Study::ClearBook);
  commit(true);
  CHECK(history3.seq==2&&progress.writes==3);
  CHECK(history3.read(2,'a')&&equalProgress(history3.buf->p,original));
  assertLatest();
  commit(true);
  CHECK(history3.seq==3&&progress.writes==3&&equalProgress(study.p,original));
  CHECK(SD.files.at(path('b'))==pupil0);
  assertLatest();
  CHECK(SD.files.at(path('m'))==backup);
  CHECK(SD.files.at(path('t'))==fragment&&!SD.files.count(path('u')));
  CHECK(SD.files.at(path('a',1))==other&&SD.files.at(path('b',0,1))==other);
  free(history3.buf);
  printf("PASS reset storage: %u checks, initial save, short write, bad readback, rename failure, undo retry, trial isolation, backup and pupil isolation\n",checks);
}
