// Compile as C++17 with ISLE_TEST, run from the project root.
#include <stdio.h>
#include <stdlib.h>
#include "../src/ui.h"
using namespace isle;
static UI app;
static PackIndex idx;
static uint16_t screen[1280*720];
static int frames=0,rounds=0,questions=0;
#define VERIFY(cond) do{if(!(cond)){fprintf(stderr,"games:%d %s book=%d u=%d kind=%d phase=%d solved=%d\n",__LINE__,#cond,active.id,app.s.p.unit,app.s.game.kind,app.s.game.phase,app.s.game.solved);exit(1);}}while(false)
static uint8_t *readAll(const char *file,size_t &n){
  FILE *f=fopen(file,"rb");VERIFY(f);
  fseek(f,0,SEEK_END);n=ftell(f);rewind(f);
  auto *p=(uint8_t*)malloc(n);
  VERIFY(p && fread(p,1,n,f)==n);fclose(f);return p;
}
static void paintFrame(){
  app.theme(app.s.dark);app.render();++frames;
  for(int i=0;i<app.nh;i++){
    auto h=app.hit[i];
    VERIFY(h.x>=0&&h.x+h.w<=1280&&h.y>=0&&h.y+h.h<=720&&h.w>=50&&h.h>=50);
    VERIFY(app.action(h.x+h.w/2,h.y+h.h/2)==h.id);
  }
  VERIFY(!app.missing&&!app.escaped&&!app.narrow);
}
static void press(int a){
  bool found=false;
  for(int i=0;i<app.nh;i++)found|=app.hit[i].id==a;
  if(!found)fprintf(stderr,"missing action %d\n",a);
  VERIFY(found);app.s.tap(a);paintFrame();
}
int main(){
  size_t n=0;app.blob=readAll("data/book.bin",n);VERIFY(n==BookBytes);
  app.pixels=screen;app.photo=[](Part,int,int,int,int){};
  for(int b=0;b<TotalBooks;b++){
    char path[64];snprintf(path,sizeof path,"books/%s.wib",BookIds[b]);
    auto raw=readAll(path,n);VERIFY(idx.parse(raw,n,b));active=idx.view;
    for(int u=0;u<active.lessons;u++)for(int k=0;k<Study::GCount;k++)for(int dark=0;dark<2;dark++){
      auto &s=app.s;s=Study{};s.today=9000;s.p.unit=u;s.dark=dark;s.rng=1067+13*u+dark;
      s.startGame(Games);paintFrame();press(Study::GChoose+k);
      auto &g=s.game;VERIFY(g.count>=2);
      if(g.phase==Study::GPreview){
        VERIFY(!s.gameTick(42));VERIFY(s.gameTick(6050));paintFrame();
      }
      while(g.phase!=Study::GDone){
        int j=g.solved;
        if(g.pairsGame()){
          int m=g.count;
          while(m<2*g.count && g.pairs[m]!=j)++m;
          VERIFY(m<2*g.count);
          if(dark&&!j){
            press(Study::GPick+j);press(Study::GPick+g.count+(m+1)%g.count);
            VERIFY(g.phase==Study::GMismatch);VERIFY(!s.gameTick(6001));VERIFY(s.gameTick(7500));paintFrame();
          }
          press(Study::GPick+j);press(Study::GPick+m);
        }else if(k==Study::GBoat){
          if(dark&&!j)press(Study::GHelp);
          while(g.phase==Study::GPlay){
            int p=0;
            while(p<g.size && ((g.used&(1<<p))||g.chars[p]!=lower(active.rows[g.ids[j]].word[g.built])))++p;
            VERIFY(p<g.size);press(Study::GPick+p);
          }
        }else{
          if(dark&&!j){press(Study::GPick+(g.answer+1)%g.choices);press(Study::GHelp);}
          press(Study::GPick+g.answer);
        }
        VERIFY(g.solved==j+1);if(g.phase==Study::GAnswer)press(Study::GNext);
      }
      VERIFY(s.stats.total==unsigned(g.count) && s.stats.stars==unsigned(g.earned) && g.earned==g.count-dark);
      VERIFY(!s.p.lesson[u]&&!s.p.drill[u]);++rounds;questions+=g.count;
      press(Study::GIsland);press(Back);VERIFY(s.page==Center);
    }
    free(raw);
  }
  printf("games OK %d rounds, %d questions, %d UI frames\n",rounds,questions,frames);
}
