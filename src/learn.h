#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "library.h"
#include "stats3.h"
#include "daily_limit.h"
#include "touch_lock.h"

namespace isle {
enum Page { Home, Units, Options, Shelf, Quiz, Detail, Spell, Done, Books, ManageShelf, Center, Plan, Errors, Report, Profiles, DrillHub, Lexicon, ExamHub, DrillRun, DrillResult, VoiceLab, FamilyLink, Island, Games, GamePlay, NoCard, Rest, Locked, ProgressHub, OrientationPage };
enum Mode { Course, Dictate, Saved, Due, Browse, BrowseError, ErrorsRound };
enum Sound { Quiet, Word, Sentence, Stop };
enum Action {
  Back=1, Star, UnitList, StudyNow, Favorites, Practice, ReviewNow, Settings, Replay,
  HearExample, DontKnow, ToSpell, Advance, Hint, Erase, Check, Reveal, Again, More,
  PrevList, NextList, FlipAuto, ChangeType, VolumeDown, VolumeUp, Dimmer, Brighter,
  BookList, RefreshBooks, AddWords=40, UndoRemove, FinishShelf, ChooseBook=60, ShelfUnit=70,
  FlipDark=80, TrackVoice, ConfirmProfile, LockScreen, UnlockScreen, RestartAudio, Orientation=90, Upright, Inverted, Choice=100, Pick=110, Letter=120, OpenCard=200, RemoveSaved=500, ToggleSaved=800
};
constexpr int Batch=10, PerPage=6;
constexpr unsigned Version=0x57490302;
struct Record {
  uint16_t due;
  uint8_t level;
  bool seen, saved, retry;
};
struct Progress {
  uint32_t version=Version;
  uint8_t unit=0, volume=100, light=160, automatic=1, chinese=0;
  uint8_t lesson[Lessons]={}, drill[Lessons]={};
  Record rec[Count]={};
  int cursor(bool dict,int u,int = 0)const{return (dict?drill:lesson)[u];}
  void setCursor(bool dict,int u,int n){(dict?drill:lesson)[u]=n;}
  void nextCursor(bool dict,int u){setCursor(dict,u,(cursor(dict,u)+1)%active.lengths[u]);}
  bool valid() const {
    if(version!=Version || unit>=active.lessons || automatic>1 || chinese>1 || light<40 || volume>200) return false;
    for(int u=0;u<active.lessons;u++) if(cursor(false,u)>=active.lengths[u] || cursor(true,u)>=active.lengths[u]) return false;
    for(auto &r:rec) if(r.level>4) return false;
    return true;
  }
};
inline char lower(char c) {return c>='A' && c<='Z'? c+32 : c;}
inline bool letter(char c) {return lower(c)>='a' && lower(c)<='z';}
inline int smaller(int a,int b){return a<b?a:b;}
inline int larger(int a,int b){return a>b?a:b;}
inline bool clash(int a,int b){
  const auto &x=active.rows[a], &y=active.rows[b];
  return a==b || (x.related && x.related==y.related) || !strcmp(x.zh,y.zh);
}
struct Study {
  Progress p;
  Page page=Home;
  Page beforeLock=Home;
  TouchLock guard;
  bool touchGuard(uint32_t now,int count,int id,bool fresh,bool inside){
    if(page!=Locked)return false;
    int old=guard.percent;
    if(guard.update(now,count,id,fresh,inside)){page=beforeLock;return true;}
    return old!=guard.percent;
  }
  Mode mode=Course;
  Sound sound=Quiet;
  uint32_t rng=71353;
  uint16_t today=0;
  bool dirty=false, storage=true, audio=true;
  // Runtime routing lives outside Progress so all existing book saves retain their ABI.
  static constexpr int PhonesMax=120;
  uint8_t phonesVolume=40;
  bool dark=false;
  // The stand belongs to the device, independent of the book and pupil.
  bool rotated=false, rotateNext=false;
  int orientationNote=0;
  bool phones=false,routeFault=false,routeWaiting=false;
  int playbackVolume() const {return phones?phonesVolume:p.volume;}
  int q[Batch]={}, length=0, step=0, wins=0, list=0;
  // These cursors never change the course unit or its lesson and dictation progress.
  int shelfUnit=0, shelfPage=0, removed=-1;
  int options[4]={}, answer=0, picked=-2, verdict=0;
  bool picture=false, mistake=false, helped=false;
  char letters[32]={}, expect[32]={};
  int typed=0, need=0, stem=0;
  #include "stats_state.inc"
  #include "reset_state.inc"
  #include "drill_state.inc"
  #include "game_state.inc"
  #include "voice_state.inc"
  int id() const {return q[step];}
  const Card &card() const {return active.rows[id()];}
  int randomInt(int n) {
    rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
    return int(rng%uint32_t(n));
  }
  int seen(int unit) const {
    int n=0;
    for(int i=active.starts[unit];i<active.starts[unit]+active.lengths[unit];i++) n+=p.rec[i].seen;
    return n;
  }
  bool due(int i) const {
    const auto &r=p.rec[i];
    return r.retry || (r.seen && r.due && today && r.due<=today);
  }
  int total(bool review=false) const {
    int n=0;
    for(int i=0;i<active.count;i++) n+=review?due(i):p.rec[i].saved;
    return n;
  }
  int savedAt(int k) const {
    for(int i=0;i<active.count;i++) if(p.rec[i].saved && k--==0) return i;
    return -1;
  }
  void saveOnShelf(int i,bool saved) {
    // The review schedule and mistake flags are independent of the bookmark.
    if(i<0 || i>=active.count || p.rec[i].saved==saved) return;
    p.rec[i].saved=saved;
    dirty=true;
    if(saved){
      int before=0;
      for(int j=0;j<i;j++) before+=p.rec[j].saved;
      list=before/PerPage;
    } else list=smaller(list,larger(0,total()-1)/PerPage);
  }
  void shuffle(int *a,int n) {
    for(int i=n-1;i>0;i--){ int j=randomInt(i+1); int t=a[i]; a[i]=a[j]; a[j]=t; }
  }
  void choices() {
    picture=card().visual && !p.chinese;
    int pool[Count], m=0;
    for(int i=0;i<active.count;i++) if((!picture || active.rows[i].visual) && !clash(i,id())) pool[m++]=i;
    shuffle(pool,m);
    options[0]=id();
    int count=1;
    for(int pass=0;pass<3 && count<4;pass++) for(int i=0;i<m && count<4;i++) {
      int c=pool[i];
      if(!pass && active.rows[c].group!=card().group) continue;
      if(pass==1 && active.rows[c].unit!=card().unit) continue;
      bool ok=true;
      for(int j=0;j<count;j++) if(clash(c,options[j])) ok=false;
      if(ok) options[count++]=c;
    }
    if(count<4) {
      picture=false;count=1;
      for(int i=0;i<active.count&&count<4;i++){
        bool ok=true;
        for(int j=0;j<count;j++)if(clash(i,options[j]))ok=false;
        if(ok)options[count++]=i;
      }
      if(count<4){page=Detail;return;}
    }
    answer=randomInt(4);
    options[0]=options[answer]; options[answer]=id();
  }
  void spelling() {
    page=Spell; typed=verdict=need=0;
    memset(letters,0,sizeof letters);
    const char *w=card().word, *cut=strstr(w," sb.");
    if(!cut) cut=strstr(w," sth.");
    if(!cut) cut=strstr(w," sb /");
    if(!cut) cut=strstr(w," / ");
    stem=cut?int(cut-w):int(strlen(w));
    for(int i=0;i<stem;i++) if(letter(w[i])) expect[need++]=lower(w[i]);
    expect[need]=0; sound=Word;
  }
  void enter() {
    picked=-2; mistake=helped=false;
    if(mode==Dictate) spelling();
    else {
      page=mode==Browse?Detail:Quiz;
      if(page==Quiz) choices();
      sound=p.automatic?Word:Stop;
    }
  }
  void beginRound(Mode m,int index=-1) {
    mode=m; length=step=wins=0;
    if(m==Browse) q[length++]=index;
    else if(m==Course || m==Dictate){
      int u=p.unit, cursor=p.cursor(m==Dictate,u);
      for(int j=cursor;j<active.lengths[u] && length<Batch;j++) q[length++]=active.starts[u]+j;
    } else {
      int pool[Count], n=0;
      for(int i=0;i<active.count;i++) if(m==Due?due(i):p.rec[i].saved) pool[n++]=i;
      shuffle(pool,n);
      for(int pass=0;pass<2;pass++) for(int i=0;i<n && length<Batch;i++)
        if(p.rec[pool[i]].retry==(pass==0)) q[length++]=pool[i];
    }
    if(length) enter();
    else page=m==Saved?Shelf:Home;
  }
  void mark() {
    if(!mistake && mode!=Browse && mode!=BrowseError)record3(id(),page==Spell?1:0,false,helped,page==Spell?letters:nullptr);
    mistake=true;
    auto &r=p.rec[id()];
    r.saved=true; r.retry=true; r.level=0; r.due=0; dirty=true;
  }
  void leave() {
    page=(mode==Saved || mode==Browse)?Shelf:(mode==BrowseError||mode==ErrorsRound)?Errors:Home;
    if(page==Errors)rankPage=smaller(rankPage,larger(0,errorCount()-1)/6);
    list=smaller(list,larger(0,(total()-1)/PerPage));
    sound=Stop;
  }
  void finish() {
    int u=p.unit;
    bool success=!mistake && !helped;
    if(mode!=Browse&&mode!=BrowseError) {
      if(!mistake)record3(id(),page==Spell?1:0,true,helped);
      if(success)++wins;
      if(mode==Course || mode==Dictate) {
        p.nextCursor(mode==Dictate,u);
      }
      dirty=true;
    }
    sound=Stop;
    if(mode==Browse||mode==BrowseError) leave();
    else if(step+1>=length) page=Done;
    else {++step; enter();}
  }
  void tap(int a) {
    sound=Quiet;
    if(page==NoCard || page==Locked)return;
    if(a==LockScreen && (page==Home || page==Options)){
      guard=TouchLock{};beforeLock=page;page=Locked;sound=Stop;return;
    }
    if(page==Rest){
      if(a==Family)beginFamily();
      if(a==Accounts){confirm=notice=0;page=Profiles;}
      return;
    }
    if(page==Options && a==Orientation){
      page=OrientationPage;orientationNote=0;sound=Stop;return;
    }
    if(page==OrientationPage){
      if(a==Back)page=Options;
      if(a==Upright || a==Inverted){rotateNext=a==Inverted;orientationNote=1;}
      return;
    }
    if(page==ProgressHub){progressTap(a);return;}
    if(a==ManageProgress && (page==Options||page==Profiles) && !confirm && !daily.blocked()){
      progressOrigin=page;page=ProgressHub;confirm=notice=clearTarget=0;sound=Stop;return;
    }
    if(page==VoiceLab||page==FamilyLink){voiceTap(a);return;}
    if(page>=Center && page<=Profiles){centerTap(a);return;}
    if(page>=DrillHub && page<=DrillResult){drillTap(a);return;}
    if(page==Island||page==Games||page==GamePlay){gameTap(a);return;}
    if(a==TrackVoice&&page==Detail){beginVoice(id());return;}
    if(a==Back) {
      if(page==ManageShelf){page=Shelf;sound=Stop;}
      else if(page==Spell && mode!=Dictate){ page=Detail; sound=Stop; }
      else if(page==Quiz || page==Detail || page==Spell || page==Done) leave();
      else {page=Home; removed=-1; sound=Stop;}
      return;
    }
    if(a==Star) {auto &r=p.rec[id()]; r.saved=!r.saved; dirty=true; return;}
    if(a==Replay || a==HearExample){sound=a==Replay?Word:Sentence;return;}
    if(a==BookList && (page==Home || page==Units)){page=Books;return;}
    switch(page) {
      case Books:break;
      case Home:
        if(a==OpenCenter){page=Center;slow=false;sound=Stop;}
        if(a==StudyNow) beginRound(Course);
        if(a==Practice) beginRound(Dictate);
        if(a==Favorites) {page=Shelf; list=0; removed=-1;}
        if(a==ReviewNow && total(true)) beginRound(Due);
        if(a==UnitList) page=Units;
        if(a==Settings) page=Options;
        break;
      case Units:
        if(a>=Pick && a<Pick+active.lessons){p.unit=a-Pick;dirty=true;page=Home;}
        break;
      case Options:
        if(a==RestartAudio){
          q[0]=active.starts[p.unit];step=0;sound=Word;
          break;
        }
        if(a==FlipDark) dark=!dark;
        if(a==FlipAuto) p.automatic^=1;
        if(a==ChangeType) p.chinese^=1;
        if(a==VolumeDown || a==VolumeUp){
          int step=a==VolumeUp?1:-1;
          if(phones)phonesVolume=smaller(PhonesMax,larger(0,phonesVolume+10*step));
          else p.volume=smaller(200,larger(0,p.volume+20*step));
        }
        if(a==Dimmer) p.light=larger(40,p.light-20);
        if(a==Brighter) p.light=smaller(240,p.light+20);
        if(a==VolumeDown || a==VolumeUp){q[0]=active.starts[p.unit]; step=0; sound=Word;}
        dirty=true;
        break;
      case Shelf:
        if(a==PrevList && list>0) --list;
        if(a==NextList && (list+1)*PerPage<total()) ++list;
        if(a==AddWords){
          shelfUnit=p.unit; shelfPage=0; removed=-1; page=ManageShelf;
        } else if(a>=RemoveSaved && a<RemoveSaved+active.count && p.rec[a-RemoveSaved].saved){
          removed=a-RemoveSaved;
          saveOnShelf(removed,false);
        } else if(a==UndoRemove && removed>=0){
          saveOnShelf(removed,true);
          removed=-1;
        } else if(a>=OpenCard && a<OpenCard+active.count && p.rec[a-OpenCard].saved){
          removed=-1; beginRound(Browse,a-OpenCard);
        } else if(a==StudyNow && total()){
          removed=-1; beginRound(Saved);
        }
        break;
      case ManageShelf:
        if(a==FinishShelf) page=Shelf;
        else if(a>=ShelfUnit && a<ShelfUnit+active.lessons){
          shelfUnit=a-ShelfUnit; shelfPage=0;
        } else if(a==PrevList && shelfPage>0) --shelfPage;
        else if(a==NextList && (shelfPage+1)*PerPage<active.lengths[shelfUnit]) ++shelfPage;
        else if(a>=ToggleSaved && a<ToggleSaved+active.count){
          const int i=a-ToggleSaved;
          if(active.rows[i].unit==shelfUnit) saveOnShelf(i,!p.rec[i].saved);
        }
        break;
      case Quiz:
        if(a==DontKnow || (a>=Choice && a<Choice+4)){
          picked=a==DontKnow?-1:a-Choice;
          if(picked!=answer) mark();
          page=Detail; sound=p.automatic?Word:Stop;
        }
        break;
      case Detail:
        if(a==ToSpell) spelling();
        if(a==Advance) finish();
        break;
      case Spell:
        if(a==Advance && verdict){finish();break;}
        if(a==Again && verdict<0){spelling();break;}
        if(verdict) break;
        if(a==Erase && typed) letters[--typed]=0;
        if(a>=Letter && a<Letter+26 && typed<need) letters[typed++]=char('a'+a-Letter);
        if(a==Hint && typed<need){
          helped=true;
          for(int i=0;i<typed;i++) if(letters[i]!=expect[i]){typed=i;break;}
          letters[typed]=expect[typed]; ++typed; letters[typed]=0;
        }
        if(a==Reveal || (a==Check && typed==need)){
          verdict=a==Check && !strcmp(letters,expect)?1:-1;
          if(verdict<0) mark();
          sound=Word;
        }
        break;
      case Done:
        if(a==More && mode==ErrorsRound){leave();break;}
        if(a==More) {
          if((mode==Course && !p.cursor(false,p.unit)) || (mode==Dictate && !p.cursor(true,p.unit))) page=Units;
          else beginRound(mode);
        }
        if(a==ReviewNow) beginRound(Due);
        break;
      default:break;
    }
  }
};
}
