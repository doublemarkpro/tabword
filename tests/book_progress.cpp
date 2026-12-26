// Host-only. No card, clock, delay or Arduino dependencies.
#include "../src/book_progress.h"
#include "../src/library.h"
#include <stdio.h>
#include <stdlib.h>
using isle::BookProgress;

static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)){ \
  fprintf(stderr,"book progress line %d: %s\n",__LINE__,#expr); exit(1); \
} } while(0)

static int events[100],count;
static void receive(int percent){
  CHECK(count<100 && percent>=0 && percent<100);
  CHECK(count?percent>events[count-1]:percent==0);
  events[count++]=percent;
}

static void simulate(size_t total,uint32_t interval){
  count=0;
  BookProgress meter(receive);
  CHECK(count==1);
  uint32_t now=0xffffffe0u;
  for(size_t done=0;done<total;){
    size_t n=total-done;
    done+=n>32768?32768:n;
    now+=interval;
    int before=count;
    meter.bytesRead(done,total,now);
    int expected=int(done*94ull/total);
    if(expected==0)expected=1;
    CHECK(count==before || events[count-1]==expected);
    CHECK(events[count-1]<=expected);
    if(done<total)CHECK(events[count-1]<94);
  }
  CHECK(events[count-1]==94);
  if(total>1024*1024)CHECK(count>=7 && count<=49);
  if(!interval && total>1024*1024)CHECK(count<=9);
  meter.checking();
  CHECK(events[count-1]==95);
  meter.validated();
  CHECK(events[count-1]==98);
  int before=count;
  meter.bytesRead(total,total,now);
  meter.checking();meter.validated();
  CHECK(count==before);
}

int main(){
  BookProgress silent;
  silent.bytesRead(1,1,0);silent.checking();silent.validated();
  CHECK(count==0);
  BookProgress failed(receive);
  failed.bytesRead(0,0,0);failed.bytesRead(0,800,4);failed.bytesRead(801,800,5);
  failed.checking();failed.validated();
  CHECK(count==1);
  failed.bytesRead(1,100,0xfffffff0u);
  CHECK(count==2 && events[1]==1);
  failed.bytesRead(10,100,53);  // 69 ms across the clock wrap
  CHECK(count==2);
  failed.bytesRead(10,100,54);
  CHECK(count==3 && events[2]==9);
  failed.bytesRead(9,100,150);
  failed.checking();failed.validated(); // A short read cannot reach verification.
  CHECK(count==3);
  count=0;
  BookProgress badCRC(receive);
  badCRC.bytesRead(123,123,10);badCRC.checking();
  CHECK(count==3 && events[2]==95);
  size_t sizes[4+isle::TotalBooks]={1,32768,32769,isle::PackLimit};
  for(int b=0;b<isle::TotalBooks;++b){
    char path[64];snprintf(path,sizeof path,"books/%s.wib",isle::BookIds[b]);
    FILE *f=fopen(path,"rb");
    CHECK(f && !fseek(f,0,SEEK_END));
    long bytes=ftell(f);
    CHECK(bytes>0 && bytes<=long(isle::PackLimit) && !fclose(f));
    sizes[4+b]=size_t(bytes);
  }
  const uint32_t delays[]={0,3,17,119};
  for(auto total:sizes)for(auto delay:delays)simulate(total,delay);
  printf("PASS load progress: 32 read patterns, failures and timer wrap (%u checks)\n",checks);
}
