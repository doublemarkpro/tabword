// Host regression for the production state machine and tap routing.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/learn.h"
#include <assert.h>

static void panelTest(isle::Page origin){
  using namespace isle;
  Study s;
  s.page=origin;
  s.p.light=180;
  s.tap(LockScreen);
  auto &guard=s.guard;
  auto point=[&](uint32_t now,int count,int id,bool fresh=false,bool inside=true){
    if(guard.panelInput(now,count,fresh))s.touchGuard(now,count,id,fresh,inside);
    assert(s.p.light==180); // Backlight state must not become a saved setting.
  };
  assert(s.page==Locked && guard.backlightOff);
  point(100,1,5);point(1800,1,5,true);
  assert(guard.backlightOff); // Locking finger still down.
  point(2000,0,-1);point(2100,1,6,true);
  assert(!guard.backlightOff && !guard.percent);
  point(4100,1,6);point(4200,2,7,true);point(6200,1,7);
  assert(s.page==Locked && !guard.percent); // No release since wake.
  point(6300,0,-1);
  point(16299,0,-1);assert(!guard.backlightOff);
  point(16300,0,-1);assert(guard.backlightOff);
  point(16310,1,8); // Stale contact is not a new touch.
  assert(guard.backlightOff);
  point(16400,0,-1);point(16500,1,9,true,false);
  assert(!guard.backlightOff);
  point(19000,1,9);assert(s.page==Locked && !guard.percent);
  point(19010,0,-1);
  point(19020,1,4,true);point(19770,1,4);
  assert(guard.percent==50);
  const uint32_t release=UINT32_MAX-900;
  point(release,0,-1);assert(!guard.percent);
  point(release+9999,0,-1);assert(!guard.backlightOff);
  point(release+10000,0,-1);assert(guard.backlightOff);
  point(release+10100,1,5,true);point(release+10110,0,-1);
  point(release+10200,1,5,true);point(release+11699,1,5);
  assert(s.page==Locked && guard.percent==99 && !guard.backlightOff);
  point(release+11700,1,5);assert(s.page==origin && !guard.percent);
  s.tap(LockScreen);
  assert(s.page==Locked && guard.backlightOff && guard.phase==TouchLock::WaitUp);
}

int main(){
  using namespace isle;
  const Page origins[]={Home,Options};
  for(auto origin:origins){
    panelTest(origin);
    Study s;
    s.page=origin;
    s.tap(LockScreen);
    assert(s.page==Locked && s.sound==Stop && !s.timedLearning());
    for(int i=1;i<3200;i++)s.tap(i);
    assert(s.page==Locked);
    auto point=[&](uint32_t now,int n,int id,bool fresh=false,bool in=true){
      return s.touchGuard(now,n,id,fresh,in);
    };
    // The same finger used to lock the tablet must first lift.
    point(0,1,1,true);point(2000,1,1);
    assert(s.page==Locked && !s.guard.percent);
    point(2020,0,0);
    // A drag-in, a second finger or a changed touch ID disarms the hold.
    point(2100,1,1,true,false);point(4000,1,1);
    assert(s.page==Locked && !s.guard.percent);
    for(int mode=0;mode<4;++mode){
      point(4100,0,0);point(4200,1,3,true);point(4950,1,3);
      assert(s.guard.percent==50);
      point(5000,mode==0?2:1,mode==1?4:3,mode==2,mode!=3);
      point(7700,1,3,true);
      assert(s.page==Locked && !s.guard.percent);
    }
    s.daily.minutes=5;s.daily.calendar(9500);s.daily.seconds=300;
    assert(!s.enforceRest()&&s.page==Locked);
    point(9000,0,0);point(9010,1,6,true);point(10509,1,6);
    assert(s.page==Locked && s.guard.percent==99);
    point(10510,0,0);assert(!s.guard.percent);
    const uint32_t start=UINT32_MAX-200;
    point(start,1,8,true);point(start+1499,1,8);
    assert(s.page==Locked);
    assert(point(start+1500,1,8) && s.page==origin);
    assert(s.enforceRest() && s.page==Rest);
  }
  printf("PASS guard: blackout, wake-only touch, 10 s timeout, home/settings, release gate, drag, short tap, multi-touch, changed ID, rollover and daily limit\n");
}
