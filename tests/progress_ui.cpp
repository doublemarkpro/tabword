// Headless rendering of the actual packed public UI. Temporary overlays
// (book reads and scans) bypass UI::render() on the board, so test both paths.
#include "../src/ui.h"
#include <stdlib.h>

using namespace isle;
static UI ui;
static PackIndex pack;
static uint16_t pixels[1280*720];
static int frames;
#define CHECK(cond) do { if(!(cond)) { \
  fprintf(stderr,"progress UI: line %d page %d frame %d: %s\n",__LINE__, \
          int(ui.s.page),frames,#cond);exit(1); \
} } while(0)

static uint8_t *load(const char *path,size_t &n){
  FILE *file=fopen(path,"rb");
  CHECK(file && !fseek(file,0,SEEK_END));
  long size=ftell(file);
  CHECK(size>0 && size<=long(PackLimit) && !fseek(file,0,SEEK_SET));
  n=size_t(size);
  auto *data=static_cast<uint8_t*>(malloc(n));
  CHECK(data && fread(data,1,n,file)==n && !fclose(file));
  return data;
}
static bool has(int id){
  for(int i=0;i<ui.nh;++i)if(ui.hit[i].id==id)return true;
  return false;
}
static void verify(){
  ++frames;
  CHECK(!ui.missing && !ui.escaped && !ui.narrow);
  for(int i=0;i<ui.nh;++i){
    auto b=ui.hit[i];
    CHECK(b.x>=0 && b.y>=0 && b.w>=50 && b.h>=50 && b.x+b.w<=1280 && b.y+b.h<=720);
    CHECK(ui.action(b.x+b.w/2,b.y+b.h/2)==b.id);
  }
}
static void render(){ui.render();verify();}
static void tap(int id){CHECK(has(id));ui.s.tap(id);render();}

static void exercise(bool dark,Page from){
  auto &s=ui.s;
  s=Study{};s.dark=dark;s.page=from;render();
  tap(Study::ManageProgress);
  CHECK(s.page==ProgressHub && !has(Study::ClearBook) && !has(Study::ClearUnit));
  s.p.rec[0].seen=true;
  render();
  CHECK(has(Study::ClearBook) && has(Study::ClearUnit) && !has(Study::ClearUnit+1));
  tap(Study::ClearUnit);
  CHECK(has(ConfirmProfile) && !has(Study::ClearBook));
  tap(Study::ResetConfirmation);
  tap(Study::ClearBook);
  CHECK(has(ConfirmProfile) && !has(Study::ClearUnit));
  s.finishClear(Study::ClearBook,false);render();
  CHECK(!has(ConfirmProfile));
  tap(Study::ResetConfirmation);
  tap(Study::ClearBook);
  auto before=s.p;
  CHECK(s.clearLearning(Study::ClearBook));
  s.finishClear(Study::ClearBook,true);render();
  CHECK(has(ConfirmProfile) && s.undoOffered());
  s.finishClear(Study::UndoClear,false);render();
  CHECK(has(ConfirmProfile) && s.undoOffered());
  s.p=before;s.finishClear(Study::UndoClear,true);render();
  CHECK(!has(ConfirmProfile));
  tap(Study::ResetConfirmation);tap(Back);CHECK(s.page==from);
  s.page=Books;render();
  for(int b=0;b<TotalBooks;++b)CHECK(has(ChooseBook+b));
  const int scan[]={0,42,100},read[]={0,53,95,98,100};
  const char *stages[]={"正在检查存储卡","正在检查教材","正在同步教材","正在写入教材","准备就绪"};
  for(auto caption:stages)for(int pct:scan){ui.checkMeter(pct,caption);verify();}
  for(int pct:read){ui.loadingBook(active.id,pct);verify();}
  s.page=Options;render();tap(LockScreen);
  CHECK(s.page==Locked && has(UnlockScreen) && !has(Study::ManageProgress));
}
int main(){
  size_t n=0;
  ui.blob=load("data/book.bin",n);
  CHECK(n==BookBytes);
  ui.pixels=pixels;ui.photo=[](Part,int,int,int,int){};
  library.mounted=true;
  for(int b=0;b<TotalBooks;++b){library.counts[b]=12;library.studied[b]=(b+1)*3;}
  for(int b=0;b<TotalBooks;++b){
    char path[64];snprintf(path,sizeof path,"books/%s.wib",BookIds[b]);
    auto raw=load(path,n);
    CHECK(pack.parse(raw,n,b));
    active=pack.view;
    for(int dark=0;dark<2;++dark){exercise(dark,Options);exercise(dark,Profiles);}
    free(raw);
  }
  free((void*)ui.blob);
  printf("PASS progress UI: %d frames, both themes, book selection, loading, reset and undo prompts, lock\n",frames);
}
