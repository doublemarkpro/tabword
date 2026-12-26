// Host-only progress reset checks. Run from the project root. The only file
// operations read the four sample .wib packs. Pupil data is entirely synthetic.
#include "../src/learn.h"
#include <stdlib.h>

using namespace isle;
static int slot, unit, checks;
#define CHECK(cond) do { ++checks; if (!(cond)) { \
  fprintf(stderr,"FAIL reset %s unit %d line %d: %s\n",BookIds[slot],unit,__LINE__,#cond); \
  exit(1); \
} } while (0)

static PackIndex indexData;
static void openBook() {
  char name[48];
  snprintf(name,sizeof name,"books/%s.wib",BookIds[slot]);
  FILE *f=fopen(name,"rb");
  CHECK(f && !fseek(f,0,SEEK_END));
  const long n=ftell(f);
  CHECK(n>0 && n<=long(PackLimit) && !fseek(f,0,SEEK_SET));
  auto *bytes=static_cast<uint8_t*>(malloc(n));
  CHECK(bytes && fread(bytes,1,n,f)==size_t(n));
  CHECK(!fclose(f) && indexData.parse(bytes,size_t(n),slot));
  active=indexData.view;
  static_assert(TotalBooks==4 && Count==220 && Lessons==8);
  CHECK(active.id==slot && active.lessons==2 && active.count==12);
  for(int u=0;u<active.lessons;++u) {
    CHECK(active.starts[u]==u*6 && active.lengths[u]==6);
    CHECK(!strcmp(active.number(u),u?"Unit 2":"Unit 1"));
    CHECK(!strcmp(active.tab(u),active.number(u)));
  }
}

static void enter(Study &s,Page from) {
  s.page=from;
  s.tap(Study::ManageProgress);
  CHECK(s.page==ProgressHub && !s.confirm);
}

static void noLearning(Page from) {
  Study s;
  // A bookmark alone is not learning progress.
  s.p.rec[0].saved=true;
  enter(s,from);
  CHECK(!s.canClear(Study::ClearBook));
  for(int i=0;i<active.lessons;++i) {
    CHECK(!s.canClear(Study::ClearUnit+i));
    s.tap(Study::ClearUnit+i);
    CHECK(!s.confirm && s.page==ProgressHub);
  }
  s.tap(Study::ClearBook);
  CHECK(!s.confirm && s.p.rec[0].saved && s.page==ProgressHub);
  s.tap(Back);
  CHECK(s.page==from);
}

static void guards() {
  Study s;
  s.page=Profiles;
  s.tap(Study::MakeCopy);
  s.tap(Study::ManageProgress);
  CHECK(s.page==Profiles && s.confirm==Study::MakeCopy);
  s.tap(Study::ResetConfirmation);
  s.daily.minutes=5;s.daily.calendar(9200);s.daily.seconds=300;
  s.tap(Study::ManageProgress);
  CHECK(s.page==Profiles && !s.confirm);
  s.daily=DailyLimit{};
  enter(s,Profiles);
  const int invalid[]={-1,0,Study::ClearUnit-1,Study::ClearUnit+active.lessons,
                       Study::UndoClear,Study::RestoreCopy};
  for(int action:invalid) {
    CHECK(!s.canClear(action) && !s.clearLearning(action));
    s.tap(action);
    CHECK(!s.confirm && !s.clearTarget);
  }
  // Independent cursors and legacy error records can exist without a seen flag.
  for(int i=0;i<active.lessons;++i) {
    const int action=Study::ClearUnit+i;
    for(int k=0;k<4;++k) {
      if(k<2)s.p.setCursor(k!=0,i,1);
      if(k==2)s.p.rec[active.starts[i]].retry=true;
      if(k==3)s.stats.words[active.starts[i]].last[0]='x';
      CHECK(s.canClear(action) && s.canClear(Study::ClearBook));
      CHECK(!s.canClear(Study::ClearUnit+(i+1)%active.lessons));
      CHECK(s.clearLearning(action) && !s.canClear(Study::ClearBook));
      CHECK(!s.clearLearning(action));
    }
  }
}

static void seed(Study &s,int profile) {
  s.profile=profile;
  s.p.unit=active.lessons-1;
  s.p.light=140;s.p.volume=120;s.p.automatic=0;s.p.chinese=1;
  s.dark=true;s.phonesVolume=30;
  s.today=9200;s.rollDay();
  s.daily.minutes=25;s.daily.calendar(s.today);s.daily.advance(104321);
  s.stats.target=12;s.stats.dictGoal=5;s.stats.fixGoal=10;
  s.stats.seconds=78;
  s.stats.calendar[s.today%35].seconds=78;
  s.postExam(97);s.postExam(68);
  for(int u=0;u<active.lessons;++u) {
    CHECK(active.lengths[u]>1);
    s.p.setCursor(false,u,active.lengths[u]-1);
    s.p.setCursor(true,u,active.lengths[u]/2);
  }
  for(int i=0;i<active.count;++i) {
    s.record3(i,0,true,false);
    s.record3(i,1,false,false,"misspelled");
    s.stats.words[i].clean=1;
    s.stats.words[i].meaning=1;
    s.stats.words[i].spellLevel=1;
    s.p.rec[i].saved=(i%2==0);
    s.p.rec[i].level=3;
    s.p.rec[i].due=s.today+7;
  }
  // Unused record capacity is neither indexed nor cleared.
  s.p.rec[Count-1].level=3;
  s.stats.words[Count-1].errors=93;
  s.dirty=false;
  CHECK(s.p.valid() && s.total(true)==active.count);
  CHECK(s.errorCount()==active.count && s.stats.stars==unsigned(active.count));
}

static void sameRecord(const Study &s,const Study &before) {
  const Progress &p=s.p,&q=before.p;
  CHECK(p.version==q.version && p.unit==q.unit && p.volume==q.volume && p.light==q.light);
  CHECK(p.automatic==q.automatic && p.chinese==q.chinese);
  CHECK(!memcmp(p.lesson,q.lesson,sizeof p.lesson) && !memcmp(p.drill,q.drill,sizeof p.drill));
  CHECK(!memcmp(p.rec,q.rec,sizeof p.rec));
  CHECK(!memcmp(&s.stats,&before.stats,sizeof s.stats));
  CHECK(s.daily.pack()==before.daily.pack() && s.daily.partial==before.daily.partial);
  CHECK(s.profile==before.profile && s.dark==before.dark && s.phonesVolume==before.phonesVolume);
}

static void verifyScope(const Study &s,const Study &before,bool whole) {
  CHECK(s.p.valid() && s.p.unit==(whole?0:before.p.unit));
  CHECK(s.total()==before.total());
  CHECK(s.p.rec[Count-1].level==3 && s.stats.words[Count-1].errors==93);
  CHECK(s.errorCount()==(whole?0:active.count-active.lengths[unit]));
  CHECK(s.total(true)==s.errorCount());
  CHECK(s.profile==before.profile && s.dark==before.dark && s.phonesVolume==before.phonesVolume);
  CHECK(s.p.volume==before.p.volume && s.p.light==before.p.light);
  CHECK(s.p.automatic==before.p.automatic && s.p.chinese==before.p.chinese);
  CHECK(s.daily.pack()==before.daily.pack() && s.daily.partial==before.daily.partial);
  // Stars, day counters, goals and exam history have no per-unit attribution.
  CHECK(!memcmp(&s.stats,&before.stats,offsetof(Stats3,words)));
  for(int u=0;u<active.lessons;++u) {
    const bool clear=whole || u==unit;
    CHECK(s.seen(u)==(clear?0:active.lengths[u]));
    CHECK(s.p.cursor(false,u)==(clear?0:active.lengths[u]-1));
    CHECK(s.p.cursor(true,u)==(clear?0:active.lengths[u]/2));
  }
  for(int i=0;i<active.count;++i) {
    // Use the row's original unit ID, independently of the start/length logic.
    const bool clear=whole || active.rows[i].unit==unit;
    Record r=clear?Record{}:before.p.rec[i];
    r.saved=before.p.rec[i].saved;
    const Word3 w=clear?Word3{}:before.stats.words[i];
    CHECK(!memcmp(&s.p.rec[i],&r,sizeof r));
    CHECK(!memcmp(&s.stats.words[i],&w,sizeof w));
  }
}

static void scopeTest(Page from,int profile) {
  const bool whole=unit<0;
  const int action=whole?Study::ClearBook:Study::ClearUnit+unit;
  Study s;
  seed(s,profile);
  const Study before=s;
  enter(s,from);
  CHECK(s.canClear(action));
  s.tap(action);
  CHECK(s.confirm==action && s.clearTarget==action);
  // Repeated taps cannot change the selected target or bypass confirmation.
  s.tap(whole?Study::ClearUnit:Study::ClearBook);
  CHECK(s.confirm==action && s.clearTarget==action);
  s.tap(Study::ResetConfirmation);
  CHECK(!s.confirm && !s.clearTarget && s.page==ProgressHub);
  s.tap(action);
  s.tap(Back);
  CHECK(!s.confirm && s.page==ProgressHub);
  sameRecord(s,before);

  s.tap(action);
  CHECK(s.confirm==action && s.clearTarget==action);
  Study failed=s;
  failed.finishClear(action,false);
  CHECK(!failed.undoOffered() && !failed.confirm && failed.notice==5);
  sameRecord(failed,before);
  failed.tap(Back);
  CHECK(failed.page==ProgressHub && !failed.notice && !failed.clearTarget);
  CHECK(s.clearLearning(action));
  verifyScope(s,before,whole);
  s.rankPage=s.list=s.step=1;s.removed=2;
  s.finishClear(action,true);
  CHECK(s.undoOffered() && s.notice==3);
  CHECK(!s.rankPage && !s.list && !s.step && s.removed==-1);
  s.tap(whole?Study::ClearUnit:Study::ClearBook);
  CHECK(s.undoOffered() && s.clearTarget==action);
  // Simulate the device adapter restoring its verified pre-clear checkpoint.
  Study restored=s;
  restored.finishClear(Study::UndoClear,false);
  CHECK(restored.undoOffered() && restored.notice==6);
  sameRecord(restored,s);
  restored.p=before.p;restored.stats=before.stats;
  restored.finishClear(Study::UndoClear,true);
  CHECK(!restored.confirm && restored.notice==4 && !restored.undoOffered());
  sameRecord(restored,before);

  s.tap(Study::ResetConfirmation);
  CHECK(!s.confirm && s.page==ProgressHub && !s.canClear(action));
  CHECK(s.canClear(Study::ClearBook)==!whole);
  s.tap(Back);
  CHECK(s.page==from);
  verifyScope(s,before,whole);
  // The first lesson and dictation after reset must offer the first card.
  s.p.unit=whole?0:unit;
  s.beginRound(Course);
  CHECK(s.page==Quiz && s.id()==active.starts[s.p.unit]);
  s.beginRound(Dictate);
  CHECK(s.page==Spell && s.id()==active.starts[s.p.unit]);
}

int main() {
  int units=0,cards=0;
  for(slot=0;slot<TotalBooks;++slot) {
    unit=-1;openBook();
    noLearning(Options);noLearning(Profiles);
    guards();
    for(int person=0;person<3;++person) {
      for(unit=-1;unit<active.lessons;++unit) {
        scopeTest(Options,person);
        scopeTest(Profiles,person);
      }
    }
    units+=active.lessons;cards+=active.count;
    free((void*)active.raw);
    active=BookView{};
  }
  printf("PASS reset: %d books, %d units, %d cards, 3 pupils, both entry points, "
         "book and unit scopes, independent cursors, bookmarks, history, cancellation and undo UI (%d checks)\n",
         TotalBooks,units,cards,checks);
}
