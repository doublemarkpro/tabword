// Exercise the same in-place RGB565 updates as the Tab5 lock screen.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/ui.h"

namespace {
constexpr int stride=1280, x=472, y=577, w=336, h=12;
static_assert(x>=466 && y>=572 && x+w<=466+348 && y+h<=572+22,
              "lockMeter must fit the panel's partial refresh rectangle");
static isle::UI ui;
static uint16_t live[stride*720], fresh[stride*720];

static void checkTheme(bool dark,bool swap){
  ui.theme(dark);
  ui.swap=swap;
  ui.s.dark=dark;
  ui.s.page=isle::Locked;
  const uint16_t paper=ui.colour(ui.Paper);
  memset(live,0x5a,sizeof live);
  ui.pixels=live;
  ui.rect(x,y,w,h,ui.Paper);
  int previous=0;
  for(int pct=0;pct<=100;pct++){
    ui.s.guard.percent=pct;
    ui.pixels=live;
    ui.lockMeter();
    // A partial update must match a first draw at the same percentage.
    memset(fresh,0x5a,sizeof fresh);
    ui.pixels=fresh;
    ui.rect(x,y,w,h,ui.Paper);
    ui.lockMeter();
    assert(!memcmp(live,fresh,sizeof live));
    for(int row=0;row<h;row++){
      const auto *line=live+(y+row)*stride+x;
      int inset=row<h/2?row:h-1-row;
      for(int col=0;col<h/2;col++){
        if(!ui.corner(h/2,col,inset)){
          assert(line[col]==paper);
          assert(line[w-1-col]==paper);
        }
      }
    }
    // The first three frames fade a round cap in place without a square stem.
    if(pct<=4){
      int green=(ui.format(live[(y+h/2)*stride+x+h/2])>>5)&63;
      if(pct)assert(dark?green>previous:green<previous);
      previous=green;
    }
    if(pct>=4){
      int extent=(w*pct+50)/100;
      const auto *mid=live+(y+h/2)*stride+x;
      assert(mid[0]==mid[extent-1]);
      if(pct<100)assert(mid[extent]!=mid[0]);
    }
    // Cancellation and restarting a hold must leave no coloured pixels.
    if(pct==1 || pct==3 || pct==58 || pct==99){
      ui.s.guard.percent=0;
      ui.pixels=live;
      ui.lockMeter();
      ui.pixels=fresh;
      ui.rect(x,y,w,h,ui.Paper);
      ui.lockMeter();
      assert(!memcmp(live,fresh,sizeof live));
    }
  }
  for(int row=0;row<720;row++)for(int col=0;col<stride;col++){
    if(row<y || row>=y+h || col<x || col>=x+w)
      assert(live[row*stride+col]==0x5a5a);
  }
}
}
int main(){
  for(int mode=0;mode<4;mode++)checkTheme(mode&1,mode&2);
  puts("PASS lock meter: 404 frames, day/night, both RGB565 byte orders, round caps, cancellation, partial redraw bounds");
}
