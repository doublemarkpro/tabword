// WebAssembly adapter for the same headers and binary assets used on Tab5.
#include "ui.h"
#include "codec.h"
using namespace isle;
extern "C" void *memcpy(void *to,const void *from,size_t n) {
  auto *x=(volatile unsigned char*)to;auto *y=(const unsigned char*)from;
  for(size_t i=0;i<n;++i) x[i]=y[i];
  return to;
}
extern "C" void *memset(void *to,int v,size_t n) {
  auto *x=(volatile unsigned char*)to;
  for(size_t i=0;i<n;++i) x[i]=(unsigned char)v;
  return to;
}
extern "C" {
  __attribute__((import_module("env"),import_name("photo"))) void photo(uint32_t,uint32_t,int,int,int,int);
  __attribute__((import_module("env"),import_name("play"))) void play(const int16_t*,int,int,int);
  __attribute__((import_module("env"),import_name("save"))) int save(int slot,unsigned settings,int onlyRecord);
  __attribute__((import_module("env"),import_name("backup"))) int backup(int slot,int restore);
  __attribute__((import_module("env"),import_name("saveOrientation"))) int saveOrientation(int inverted);
}
#define EX(name) extern "C" __attribute__((export_name(#name)))
static UI ui;
// Books start on 4-byte boundaries for the PackHeader, Glyph and DiskRow ABI.
alignas(4) static uint8_t data[PREVIEW_BYTES];
static PackIndex packs[TotalBooks];
static Progress records[TotalBooks*3];
static Stats3 histories[TotalBooks*3];
static uint32_t lastTick=0,lastInput=0,activeTime=0;
static unsigned common=0;
static uint16_t pixels[1280*720];
static int16_t pcm[AudioLimit];
// Explicit startup prevents wasm-ld from re-running global constructors on
// each call to an exported function, which would reset the lesson on input.
extern "C" void __wasm_call_ctors();
EX(construct) void construct() { __wasm_call_ctors(); }
EX(book) uint8_t* book() {return data;}
EX(frame) uint16_t* frame() {return pixels;}
EX(progress) Progress* progress(int slot) {return &records[slot];}
EX(progressSize) int progressSize() {return sizeof(Progress);}
EX(stats) Stats3* stats(int slot) {return &histories[slot];}
EX(statsSize) int statsSize() {return sizeof(Stats3);}
EX(profile) int profile() {return ui.s.profile;}
EX(version) uint32_t version() {return Version;}
EX(page) int page() {return ui.s.page;}
EX(volume) int volume() {return active.id;}
EX(panelOff) int panelOff() {return ui.s.page==Locked && ui.s.guard.backlightOff;}
EX(layout) uint32_t layout(int slot) {return packs[slot].view.layout;}
EX(lessons) int lessons() {return active.lessons;}
EX(light) int light() {return ui.s.p.light;}
EX(darkMode) int darkMode() {return ui.s.dark;}
EX(setDay) void setDay(int day) {ui.s.today=day;ui.s.rollDay();}
EX(render) void render() {
  if(panelOff()){
    ui.nh=0;
    memset(pixels,0,sizeof pixels);
    return;
  }
  if(ui.s.page==Books)for(int i=0;i<TotalBooks;i++){
    int n=0;
    const auto &p=records[ui.s.profile*TotalBooks+i];
    for(int j=0;j<library.counts[i];j++)n+=p.rec[j].seen;
    library.studied[i]=n;
  }
  ui.theme(ui.s.dark);ui.render();
}
EX(hit) int hit(int x,int y) {return ui.action(x,y);}
static uint32_t sum32(const uint8_t *p,size_t n) {
  uint32_t table[256];
  for(unsigned i=0;i<256;i++){
    uint32_t v=i;
    for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
    table[i]=v;
  }
  uint32_t c=~0u;
  while(n--)c=table[(c^*p++)&255]^(c>>8);
  return ~c;
}
// Stage 0 validates the UI blob, then each stage verifies exactly one volume.
// Startup is synchronous. A manual rescan yields a frame between stages.
EX(scanPart) int scanPart(int part) {
  static size_t off=0;
  static int next=0;
  if(part==0){
    library.mounted=false;
    next=0;off=BookBytes;
    if(off>sizeof data || sum32(data,off)!=BookCRC)return 0;
    next=1;return 1;
  }
  if(part<1 || part>TotalBooks || part!=next)return 0;
  const int n=part-1;
  off=(off+3)&~size_t(3);
  if(off+sizeof(PackHeader)>sizeof data)return 0;
  auto raw=data+off;
  const auto &h=*reinterpret_cast<const PackHeader*>(raw);
  if(!h.plausible(n,h.bytes)||h.bytes>sizeof data-off||sum32(raw+16,h.bytes-16)!=h.crc||
     !packs[n].parse(raw,h.bytes,n))return 0;
  library.counts[n]=h.count;
  off+=h.bytes;++next;
  if(part!=TotalBooks)return 1;
  library.mounted=(off==sizeof data);
  return library.mounted;
}
EX(scan) int scan() {
  for(int part=0;part<=TotalBooks;part++)if(!scanPart(part))return 0;
  return 1;
}
EX(checkMeter) void checkMeter(int percent){ui.checkMeter(percent);}
static unsigned packedSettings() {
  const auto &p=ui.s.p;
  return p.volume|(p.light<<8)|(p.automatic<<16)|(p.chinese<<17)|(ui.s.dark<<18);
}
static void selectBook(int slot) {
  active=packs[slot].view;
  int index=ui.s.profile*TotalBooks+slot;
  auto &p=ui.s.p;
  p=records[index];
  if(!p.valid())p=Progress{};
  ui.s.stats=histories[index];
  ui.s.rollDay();
  activeTime=0;
  unsigned light=(common>>8)&255;
  ui.s.dark=false;
  if((common&255)<=200 && light>=40 && light<=240) {
    p.volume=common&255; p.light=light;
    p.automatic=(common>>16)&1; p.chinese=(common>>17)&1;
    // Older settings stop at bit 17 and therefore restore in light mode.
    ui.s.dark=(common>>18)&1;
  } else common=packedSettings();
}
static void persist(bool onlyRecord=false) {
  auto &s=ui.s;
  int index=s.profile*TotalBooks+active.id;
  records[index]=s.p;
  histories[index]=s.stats;
  if(s.page==Options)common=packedSettings();
  s.storage=save(index,common,onlyRecord);
  s.dirty=false;
}
EX(init) void init(unsigned seed,int day,int storage,int audio,int slot,unsigned settings,int pupil,int inverted) {
  ui.pixels=pixels;ui.blob=data;ui.swap=false;
  ui.photo=[](Part p,int x,int y,int w,int h){
    const auto start=p.offset==cover.offset?data:active.raw;
    photo(uint32_t(start-data)+p.offset,p.size,x,y,w,h);
  };
  common=settings;
  auto &s=ui.s;
  s.storage=storage; s.audio=audio; s.rng=seed|1; s.today=day;
  s.profile=pupil>=0 && pupil<3?pupil:0;
  s.rotated=s.rotateNext=inverted==1;
  selectBook(slot>0&&slot<TotalBooks?slot:0);
}
static void loadProfile() {
  auto &s=ui.s;
  int a=s.confirm;
  s.confirm=0;
  persist();
  bool ok=false;
  if(a>=Study::UseProfile && a<Study::UseProfile+3){
    s.profile=a-Study::UseProfile;
    selectBook(active.id);persist();ok=true;
  }else if(s.storage && (a==Study::MakeCopy || a==Study::RestoreCopy)){
    int index=s.profile*TotalBooks+active.id;
    ok=backup(index,a==Study::RestoreCopy);
    if(ok && a==Study::RestoreCopy){
      ok=records[index].valid();
      if(ok)selectBook(active.id);
      persist();
    }
  }
  s.notice=ok?1:2;
}
// Keep this undo point in memory only. Restoring the calendar, goals or
// daily counters could undo a date change while the result was displayed.
struct LearningSnapshot {
  Progress p;
  Word3 words[Count];
  void capture(const Study &s){
    p=s.p;
    memcpy(words,s.stats.words,sizeof words);
  }
  void restore(Study &s)const{
    s.p=p;
    memcpy(s.stats.words,words,sizeof words);
  }
};
static LearningSnapshot beforeClear;
static int undoOwner=-1;
static void confirmClear(){
  auto &s=ui.s;
  const int index=s.profile*TotalBooks+active.id;
  const int a=s.confirm;
  const bool undo=a==Study::UndoClear;
  if(undo ? (undoOwner!=index || !s.undoOffered()) : !s.canClear(a))return;
  LearningSnapshot previous;
  previous.capture(s);
  if(undo)beforeClear.restore(s);
  else if(!s.clearLearning(a))return;
  persist(true);
  if(!s.storage){
    previous.restore(s);
    records[index]=s.p;
    histories[index]=s.stats;
  }else if(undo)undoOwner=-1;
  else {
    beforeClear=previous;
    undoOwner=index;
  }
  s.finishClear(a,s.storage);
}
static int dispatch() {
  auto &s=ui.s;
  if(s.dirty)persist();
  int command=s.voiceRequest;
  s.voiceRequest=0;
  auto which=s.sound;
  s.sound=Quiet;
  if(command){
    if(command<Study::VoiceWord||command>Study::VoiceModel)return 3;
    if(command!=Study::VoiceModel)s.voiceSentence=command==Study::VoiceSentence;
    which=s.voiceSentence?Sentence:Word;
  }
  if(which!=Quiet && s.audio) {
    if(which==Stop || (!s.p.volume && !command)) play(nullptr,0,0,0);
    else {
      const auto &card=command?active.rows[s.voiceIndex]:s.card();
      auto part=which==Sentence?card.sentence:card.voice;
      if(part.size*2<=AudioLimit && part.offset+part.size<=active.bytes) {
        decodeVoice(active.raw+part.offset,part.size,pcm);
        int n=part.size*2;
        if(command){
          s.modelMs=n/16;
          for(int k=0;k<Study::WaveBars;k++){
            int peak=0;
            for(int j=n*k/Study::WaveBars;j<n*(k+1)/Study::WaveBars;j++)
              peak=larger(peak,pcm[j]<0?-pcm[j]:pcm[j]);
            s.modelWave[k]=smaller(100,peak/240);
          }
        }
        play(pcm,n,s.p.volume,s.slow?12500:16000);
      }
    }
  }
  return 1;
}
EX(tick) int tick(uint32_t now) {
  auto &s=ui.s;
  uint32_t dt=now-lastTick;
  lastTick=now;
  bool studying=s.page==Quiz||s.page==Detail||s.page==Spell||s.page==GamePlay||
                s.page==DrillRun||s.page==VoiceLab||s.page==Lexicon;
  if(studying && now-lastInput<45000 && dt<1000){
    activeTime+=dt;
    if(activeTime>=1000){
      activeTime-=1000;++s.stats.seconds;++s.stats.calendar[s.today%35].seconds;
      if(!(s.stats.seconds%30))persist();
    }
  }
  if(!s.drillTick(now)&&!s.gameTick(now))return 0;
  return dispatch();
}
EX(flush) void flush() {persist();}
static int act(int a) {
  // Hardware keys also respect the hit list, including disabled buttons.
  bool enabled=false;
  for(int i=0;i<ui.nh;i++) enabled|=ui.hit[i].id==a;
  if(!a || !enabled) return 0;
  lastInput=lastTick;
  auto &s=ui.s;
  if(a==RefreshBooks)return 2;
  if(a==ConfirmProfile && s.page==Profiles){loadProfile();return 1;}
  if(a==ConfirmProfile && s.page==ProgressHub){confirmClear();return 1;}
  if(a>=ChooseBook&&a<ChooseBook+TotalBooks){
    play(nullptr,0,0,0);
    persist();
    selectBook(a-ChooseBook);
    s.page=Units;s.sound=Quiet;s.list=s.step=0;
    persist();
    return 1;
  }
  const bool choosing=s.page==OrientationPage && (a==Upright||a==Inverted);
  const bool previous=s.rotateNext;
  s.tap(a);
  if(choosing && !saveOrientation(s.rotateNext)){
    s.rotateNext=previous;
    s.orientationNote=2;
  }
  if(!s.undoOffered())undoOwner=-1;
  if(s.page==Locked)s.guard.panelInput(lastTick,0,false); // Click arrives on release.
  return dispatch();
}
EX(hold) int hold(uint32_t now,int count,int id,int fresh,int x,int y){
  auto &s=ui.s;
  if(s.page!=Locked)return 0;
  const bool wasOff=s.guard.backlightOff;
  const bool accept=s.guard.panelInput(now,count,fresh);
  const bool change=accept && s.touchGuard(now,count,id,fresh,ui.action(x,y)==UnlockScreen);
  return change || wasOff!=s.guard.backlightOff;
}
EX(touch) int touch(int x,int y) {return act(hit(x,y));}
EX(key) int key(int k) {
  if(ui.s.page==Locked)return 0;
  if(k==27) return act(Back);
  if(k==8) return act(Erase);
  if(k==32) return act(Replay)||act(Study::GListen)||act(Study::VoiceModel);
  if(k=='c'&&ui.s.page==Home)return act(Study::OpenCenter);
  if(ui.s.page==Games && k>='1'&&k<='5')return act(Study::GChoose+k-'1');
  if(ui.s.page==GamePlay){
    auto &g=ui.s.game;
    if(k==13)return act(Study::GHide)||act(Study::GNext)||act(Study::GRestart);
    if(k>='1'&&k<='8')return act(Study::GPick+k-'1');
    if(g.kind==Study::GBoat)for(int i=0;i<g.size;i++)
      if(g.chars[i]==k && act(Study::GPick+i))return 1;
    return 0;
  }
  if(ui.s.page==ManageShelf){
    if(k==13)return act(FinishShelf);
    if(k>='1'&&k<'1'+active.lessons)return act(ShelfUnit+k-'1');
    return 0;
  }
  if(k==13) return act(Check)||act(Again)||act(Advance)||act(More)||act(StudyNow)||act(Study::DBegin);
  if(ui.s.page==Units && k>='1' && k<'1'+active.lessons)return act(Pick+k-'1');
  if(k>='1' && k<='4') return act((ui.s.page==Books?ChooseBook:Choice)+k-'1');
  if(k=='b' && (ui.s.page==Home||ui.s.page==Units))return act(BookList);
  if(k>='a' && k<='z') {
    if((ui.s.page==Quiz||ui.s.page==DrillRun) && k<='d' && act(Choice+k-'a')) return 1;
    return act(Letter+k-'a');
  }
  return 0;
}
