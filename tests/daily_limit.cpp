// Host-only tests. No Arduino, SD or hardware clock required.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/learn.h"
#include <assert.h>
using namespace isle;
int main(){
  DailyLimit d;
  assert(!d.minutes && !d.blocked() && !d.clockOK);
  for(unsigned m=0;m<=125;++m)assert(d.valid(m)==(m<=120&&m%5==0));
  assert(!d.unpack(0) && !d.unpack(UINT64_MAX));
  assert(d.advance(750)==0 && d.advance(1270)==2 && d.partial==20);
  d.minutes=5;
  assert(d.blocked() && d.advance(2000)==0);
  d.calendar(9000);
  assert(d.clockOK && !d.blocked() && d.seconds==2);
  assert(d.advance(297979)==297 && !d.blocked());
  assert(d.advance(1)==1 && d.blocked() && !d.partial);
  uint64_t pupils[]={d.pack(),DailyLimit{}.pack(),DailyLimit{}.pack()};
  assert(d.unpack(pupils[1]) && !d.minutes && !d.seconds);
  d.calendar(9000);d.minutes=15;d.advance(62000);
  pupils[1]=d.pack();
  assert(d.unpack(pupils[0]) && d.blocked());
  d.calendar(9000);assert(d.blocked());
  d.minutes=10;assert(!d.blocked() && d.seconds==300);
  d.minutes=0;d.advance(5000);d.minutes=5;
  assert(d.blocked() && d.seconds==305);
  d.calendar(0);assert(d.blocked() && !d.clockOK && d.seconds==305);
  d.calendar(8999);assert(d.blocked() && !d.clockOK);
  d.calendar(8999,true);assert(d.blocked() && d.clockOK && d.seconds==305);
  d.calendar(9000);assert(!d.seconds && d.minutes==5 && !d.blocked());
  assert(d.unpack(pupils[1]) && d.minutes==15 && d.seconds==62);
  Study s;
  s.daily.calendar(9020);s.daily.minutes=5;
  for(int book=0;book<4;++book){
    active.id=book;s.p=Progress{};s.stats=Stats3{};
    s.daily.advance(75000);
    assert(s.daily.seconds==unsigned((book+1)*75));
  }
  s.page=GamePlay;s.sound=Word;s.dAuto=true;
  assert(s.timedLearning() && s.enforceRest() && s.page==Rest);
  assert(!s.dAuto && s.sound==Quiet && !s.timedLearning());
  s.tap(Back);s.tap(StudyNow);assert(s.page==Rest);
  s.tap(Study::Accounts);assert(s.page==Profiles && !s.enforceRest());
  s.tap(Back);assert(s.enforceRest() && s.page==Rest);
  s.tap(Study::Family);assert(s.page==FamilyLink && !s.enforceRest());
  s.tap(Back);assert(s.page==Rest && !s.enforceRest());
  s.tap(Study::Family);s.daily.minutes=10;s.tap(Back);
  assert(s.enforceRest() && s.page==Home);
  s.page=VoiceLab;s.voiceRequest=Study::VoiceRecord;s.daily.minutes=5;
  assert(s.enforceRest() && s.page==Rest && !s.voiceRequest);
  s.daily.calendar(9021);assert(s.enforceRest() && s.page==Home);
  puts("PASS daily limits: bounds, clock, rollover, pupils, books, rest and family exit");
}
