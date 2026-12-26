#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_netif.h>
extern bool wifiLowLevelInit(bool); // Arduino 3.3.11 ESP-Hosted initialization without starting a default AP
#include <WebServer.h>
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>
#include <esp_ota_ops.h>
#include <M5Unified.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_rom_crc.h>
#include "codec.h"
#include "ui.h"
#include "bookstore.h"
#include "headphones.h"
#include "speaker_health.h"
#include <soc/i2s_struct.h>
#include "frame_presenter.h"
#include "esp_system.h"
static_assert(CONFIG_BOOTLOADER_OFFSET_IN_FLASH==0x2000, "ESP32-P4 layout required");
static_assert(CONFIG_ESP32P4_REV_MAX_FULL<300, "Use original Tab5, not Tab5X");
extern "C" const uint8_t isle_blob[], isle_end[];

namespace {
isle::UI ui;
auto &study=ui.s;
M5Canvas canvas(&M5.Display);
Preferences progress;
isle::Storage store;
bool trial=false;
isle::Headphones headphones;
bool refreshOutput=false,monitorOutput=false;
uint32_t lastJackCheck=0;
void setPlaybackLevel(){
  if(study.audio)M5.Speaker.setVolume(headphones.ready()?study.playbackVolume():0);
}
void routeAudio(bool force=false){
  if(!monitorOutput)return;
  uint32_t now=millis();
  if(!force && now-lastJackCheck<20)return;
  lastJackCheck=now;
  bool changed=headphones.poll();
  if(changed || force){
    study.phones=headphones.connected();
    study.routeFault=headphones.fault();
    study.routeWaiting=!headphones.ready()&&!study.routeFault;
    if(changed)refreshOutput=true;
    setPlaybackLevel();
  }
}
char progressKey[16]={};
bool nvs=false, ready=false, dim=false, lessonStored=true;
// The low 18 bits retain the v2.1 settings format. Keep these device-wide
// values across book loads without changing the stored Progress layout.
constexpr uint32_t DarkBit=1u<<18;
struct DeviceOptions {
  uint32_t value=0,saved=0,editedAt=0;
  uint8_t savedPhones=0;
  bool pending=false,failed=false;
} options;
uint32_t packedOptions(){
  return study.p.volume | (uint32_t(study.p.light)<<8) |
    (uint32_t(study.p.automatic)<<16) | (uint32_t(study.p.chinese)<<17) |
    (study.dark?DarkBit:0u);
}
void applyOptions(uint32_t v){
  study.p.volume=v&255;
  study.p.light=(v>>8)&255;
  study.p.automatic=(v>>16)&1;
  study.p.chinese=(v>>17)&1;
  study.dark=(v&DarkBit)!=0;
}
void syncBrightness(){
  // Tab5's Light_PWM already owns GPIO22. Change only the LEDC duty.
  const bool off=study.page==isle::Locked && study.guard.backlightOff;
  const uint8_t level=off?0:dim?16:study.p.light;
  if(M5.Display.getBrightness()!=level)M5.Display.setBrightness(level);
}
bool lockedInput(uint32_t now,int count,int id,bool fresh,bool inside){
  if(study.page!=isle::Locked)return false;
  bool wasOff=study.guard.backlightOff;
  bool accept=study.guard.panelInput(now,count,fresh);
  if(wasOff!=study.guard.backlightOff)syncBrightness();
  return accept && study.touchGuard(now,count,id,fresh,inside);
}
void readOptions(){
  if(nvs && progress.isKey("settings")){
    const uint32_t v=progress.getUInt("settings",0);
    if((v&255)<=200 && ((v>>8)&255)>=40 && ((v>>8)&255)<=240){
      applyOptions(v);
      options.value=options.saved=packedOptions();
      syncBrightness();
    }
  }
  if(nvs && progress.isKey("phones")){
    const auto v=progress.getUChar("phones",40);
    if(v<=isle::Study::PhonesMax)study.phonesVolume=v;
  }
  options.savedPhones=study.phonesVolume;
}
void queueOptions(){
  if(trial)return;
  options.value=packedOptions();
  options.pending=options.value!=options.saved || options.savedPhones!=study.phonesVolume;
  if(!options.pending)options.failed=false;
  study.storage=nvs && lessonStored && !options.failed;
  options.editedAt=millis();
}
void flushOptions(bool leaving=false){
  if(trial || !nvs || !options.pending)return;
  if(!leaving && millis()-options.editedAt<(options.failed?5000u:600u))return;
  if(options.value!=options.saved && progress.putUInt("settings",options.value)==4)
    options.saved=options.value;
  if(options.savedPhones!=study.phonesVolume && progress.putUChar("phones",study.phonesVolume)==1)
    options.savedPhones=study.phonesVolume;
  options.pending=options.value!=options.saved || options.savedPhones!=study.phonesVolume;
  options.failed=options.pending;
  study.storage=lessonStored && !options.failed;
  if(options.failed)options.editedAt=millis();
}
int16_t *pcm[3]={};
#include "word_output.h"
tab5lcd::Presenter screen;
uint32_t lastInput=0, lastRtc=0;
void fail(const char *reason) {
  Serial.println(reason);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.setTextSize(3);
  M5.Display.drawString(reason,26,55);
}
bool rtcReady=false;
void refreshDay() {
  lastRtc=millis();
  rtcReady=false;
  if(!M5.Rtc.isEnabled()) return;
  auto d=M5.Rtc.getDate();
  if(d.year<2024 || d.year>2099 || d.date<1 || d.date>31 || d.month<1 || d.month>12) return;
  const int days[]={31,28+(d.year%4==0),31,30,31,30,31,31,30,31,30,31};
  if(d.date>days[d.month-1])return;
  rtcReady=true;
  static constexpr int start[]={0,31,59,90,120,151,181,212,243,273,304,334};
  const int years=d.year-2000;
  study.today=365*years+(years+3)/4+start[d.month-1]+d.date+(years%4==0 && d.month>2);
}
void playSound(bool explicitReplay=false){
  if(study.sound==isle::Quiet)return;
  auto which=study.sound;
  study.sound=isle::Quiet;
  if(which==isle::Stop){M5.Speaker.stop(0);return;}
  if(!output.allocated() || study.voiceRecording)return;
  routeAudio(true);
  auto part=which==isle::Sentence?study.card().sentence:study.card().voice;
  if(part.size*2>isle::AudioLimit || part.offset+part.size>isle::active.bytes) return;
  static unsigned next=0;
  auto samples=pcm[next]; next=(next+1)%3;
  decodeVoice(isle::active.raw+part.offset,part.size,samples);
  if(explicitReplay)output.replay(part.offset);
  if(output.play(samples,part.size*2,study.slow?12500:16000))output.lastPart=part.offset;
}
void blit(int x,int y,int width,int height){
  if(screen.active()){
    screen.present(ui.pixels,ui.swap,[](){routeAudio();});
    return;
  }
  // Legacy single-buffer fallback if the panel could not allocate two pages.
  M5.Display.setClipRect(x,y,width,height);
  canvas.pushSprite(0,0);
  M5.Display.clearClipRect();
}
void closeTimedSession();
void releaseUndo();
void displayFrame(bool keysOnly=false,int meter=-1) {
  static int previous=-1;
  static bool wasDark=false;
  if(!trial && study.enforceRest()){
    keysOnly=false;meter=-1;
    if(study.page==isle::Rest)closeTimedSession();
  }
  if(!study.undoOffered())releaseUndo();
  uint32_t started=millis();
  if(study.page!=isle::Options || refreshOutput)meter=-1;
  const bool same=previous==int(study.page) && wasDark==study.dark && !refreshOutput;
  if(!same)keysOnly=false;
  if(meter>=0)ui.level(meter);
  else {
    refreshOutput=false;
    ui.render();
  }
  uint32_t painted=millis();
  if(screen.active()){
    blit(0,0,1280,720);
  }else if(meter>=0){
    blit(750,151+100*meter,348,60);
  }else if(keysOnly){
    // Keystrokes change only the blanks / letters and the confirmation key.
    blit(0,208,1280,104);
    blit(1056,590,224,120);
  }else if(same && study.page==isle::Spell){
    // The keycaps stay identical between check, retry and the next word.
    // Include the entire header (including the bookmark), prompt and verdict.
    blit(0,0,1280,377);
    blit(16,592,171,112);
    blit(1056,590,224,120);
  }else blit(0,0,1280,720);
  previous=int(study.page);wasDark=study.dark;
  #ifdef WORD_ISLE_PROFILE
  Serial.printf("TIMING page=%d keys=%d render=%lu transfer=%lu total=%lu\n",int(study.page),int(keysOnly),
    (unsigned long)(painted-started),(unsigned long)(millis()-painted),(unsigned long)(millis()-started));
  #else
  (void)started;
  (void)painted;
  #endif
}
#include "history3.h"
// Spending is per pupil, never restored with the contents of a textbook.
const char *const limitKeys[]={"day0","day1","day2"};
uint64_t storedTime=0;
uint32_t partialTime[3]={},partialDay[3]={},lastTimeWrite=0,accountedAt=0;
bool timeDirty=false;
unsigned familyLimitMinutes(){return study.daily.minutes;}
unsigned familyUsedSeconds(){return study.daily.seconds;}
bool familyClockReady(){return study.daily.clockOK;}
void loadFamilyTime(){
  auto &d=study.daily;d=isle::DailyLimit{};
  const char *key=limitKeys[study.profile];
  if(nvs && progress.isKey(key))d.unpack(progress.getULong64(key,0));
  storedTime=d.pack();
  d.calendar(rtcReady?study.today:0);
  if(partialDay[study.profile]==d.day)d.partial=partialTime[study.profile];
  lastTimeWrite=accountedAt=millis();
}
bool familyFlushTime(){
  if(trial)return true;
  auto &d=study.daily;
  partialTime[study.profile]=d.partial;partialDay[study.profile]=d.day;
  if(timeDirty){history3.queue();timeDirty=false;}
  lastTimeWrite=millis();
  const uint64_t word=d.pack();
  if(word==storedTime)return true;
  const char *key=limitKeys[study.profile];
  if(!nvs || progress.putULong64(key,word)!=sizeof(word) || progress.getULong64(key,0)!=word){
    study.storage=false;return false;
  }
  storedTime=word;
  return true;
}
bool familySetLimit(unsigned minutes){
  if(trial || !nvs || !isle::DailyLimit::valid(minutes))return false;
  auto &d=study.daily;
  uint8_t before=d.minutes;
  d.minutes=uint8_t(minutes);
  if(familyFlushTime())return true;
  d.minutes=before;
  return false;
}
void familyClockChanged(){
  if(trial)return;
  study.daily.calendar(rtcReady?study.today:0,true);
  familyFlushTime();
}
void accountLearning(uint32_t now){
  uint32_t dt=now-accountedAt;accountedAt=now;
  if(trial)return;
  if(study.timedLearning() && !dim && now-lastInput<45000 && dt<5000){
    const unsigned n=study.daily.advance(dt);
    if(n){
      study.rollDay();study.stats.seconds+=n;
      study.stats.calendar[study.today%35].seconds+=n;
      timeDirty=true;
    }
  }
  if(now-lastTimeWrite>=30000)familyFlushTime();
}
#include "ota3.h"
void restoreLesson(){
  using namespace isle;
  snprintf(progressKey,sizeof progressKey,"%s%08lx",BookIds[active.id],(unsigned long)active.layout);
  study.p=Progress{};
  if(!study.profile && nvs && progress.isKey(progressKey) && progress.getBytesLength(progressKey)==sizeof(study.p)){
    if(progress.getBytes(progressKey,&study.p,sizeof(study.p))!=sizeof(study.p)||!study.p.valid())study.p=Progress{};
  }
  // Older installs without a global settings key inherit the first book.
  if(!options.value)options.saved=options.value=packedOptions();
  applyOptions(options.value);
  history3.load();
}
void checkMeter(int pct,const char *caption="正在检查教材"){
  ui.checkMeter(pct,caption);
  blit(0,0,1280,720);
}
void scanProgress(int percent){
  checkMeter(percent,"正在检查存储卡");
}
int loadingBook=0;
void bookProgress(int percent){
  ui.loadingBook(loadingBook,percent);
  if(!percent)blit(307,223,666,274);
  else blit(339,351,602,110);
}
bool chooseVolume(int slot,bool force=false){
  using namespace isle;
  M5.Speaker.stop(0);
  if(!familyFlushTime() || !history3.flush(true))return false;
  if(slot!=active.id||force||!active.raw){
    loadingBook=slot;
    if(!store.load(slot,force,bookProgress)){
      library.failed=slot;library.counts[slot]=0;study.page=Books;displayFrame();return false;}
    restoreLesson();
    if(nvs&&!trial && progress.putUChar("current",slot)!=1)lessonStored=study.storage=false;
    bookProgress(100);
    syncBrightness();
    routeAudio(true);
  }
  study.page=Units;study.sound=Quiet;study.list=study.step=0;
  displayFrame();
  return true;
}
#include "reset_store.h"
void releaseUndo(){resetStore.discard();}
void handleProfile(){
  using namespace isle;
  int a=study.confirm;study.confirm=0;
  bool ok=false;
  if(!trial && familyFlushTime() && history3.flush(true)){
    if(a==Study::MakeCopy)ok=history3.save('m');
    if(a==Study::RestoreCopy&&history3.read(study.profile,'m')){
      history3.take();saveLesson();ok=history3.flush(true);
    }
    if(a>=Study::UseProfile&&a<Study::UseProfile+3&&nvs){
      int next=a-Study::UseProfile;
      if(progress.putUChar("pupil",next)==1){
        study.profile=next;loadFamilyTime();restoreLesson();ok=true;
      }
    }
  }
  study.notice=ok?1:2;displayFrame();
}
bool loadAvailable(int preferred){
  using namespace isle;
  for(int j=0;j<TotalBooks;j++){
    int slot=(preferred+j)%TotalBooks;
    loadingBook=slot;
    if(library.counts[slot]&&store.load(slot,true,bookProgress)){
      restoreLesson();bookProgress(100);study.page=Home;return true;
    }
  }
  study.page=NoCard;return false;
}
void processTouch(int x,int y) {
  const int action=ui.action(x,y);
  if(!action) return;
  if(study.page==isle::OrientationPage && (action==isle::Upright || action==isle::Inverted)){
    const bool previous=study.rotateNext;
    study.tap(action);
    const uint8_t value=study.rotateNext;
    if(!trial && (!nvs || (previous!=value &&
       (progress.putUChar("flip180",value)!=1 || progress.getUChar("flip180",2)!=value)))){
      study.rotateNext=previous;study.orientationNote=2;
    }
    displayFrame();return;
  }
  if(action==isle::ConfirmProfile && study.page==isle::ProgressHub){
    int request=study.confirm;
    bool ok=resetStore.commit();
    study.finishClear(request,ok);
    displayFrame();return;
  }
  if(action==isle::ConfirmProfile && study.page==isle::Profiles){handleProfile();return;}
  if(action==isle::RefreshBooks){
    store.scan(true,scanProgress);if(!isle::active.raw)loadAvailable(0);
    if(study.page==isle::Books)history3.overview();
    displayFrame();return;
  }
  if(action>=isle::ChooseBook&&action<isle::ChooseBook+isle::TotalBooks){
    chooseVolume(action-isle::ChooseBook);return;
  }
  const bool typing=((action>=isle::Letter && action<isle::Letter+26)||action==isle::Erase)
    && (study.page==isle::Spell || study.page==isle::DrillRun);
  const bool inSettings=study.page==isle::Options;
  const bool learning=study.timedLearning();
  const bool volume=action==isle::VolumeUp || action==isle::VolumeDown;
  const bool brightness=action==isle::Brighter || action==isle::Dimmer;
  if(!brightness)routeAudio(true);
  const int oldLevel=brightness?study.p.light:study.playbackVolume();
  study.tap(action);
  if(action==isle::LockScreen && study.page==isle::Locked){
    dim=false;
    syncBrightness(); // Darken before painting the lock page. Keep touch and DSI live.
  }
  if(study.page==isle::Books)history3.overview();
  if(learning && !study.timedLearning() && !trial)familyFlushTime();
  if(study.dirty){
    if(inSettings){
      if(brightness)syncBrightness();
      if(volume)setPlaybackLevel();
      queueOptions();
    }else if(!trial){
      saveLesson();
    }
    study.dirty=false;
  }
  if(inSettings && action==isle::RestartAudio)output.start(true);
  playSound(action==isle::Replay || action==isle::HearExample || action==isle::Study::GListen);
  if(inSettings && (brightness || volume)){
    const int level=brightness?study.p.light:study.playbackVolume();
    if(level!=oldLevel || refreshOutput)displayFrame(false,brightness?1:0);
    return;
  }
  if(action!=isle::Replay && action!=isle::HearExample)displayFrame(typing);
  if(inSettings && study.page!=isle::Options)flushOptions(true);
}
#include "usb_books.h"
#include "connect3.h"
#include "voice3.h"
void closeTimedSession(){
  M5.Speaker.stop(0);
  voiceSession.forget();
  familyFlushTime();
  history3.flush(true);
}
}

void setup(){
  auto cfg=M5.config();
  cfg.internal_spk=true;
  cfg.internal_mic=true;
  M5.begin(cfg);
  Serial.setRxBufferSize(12288);
  Serial.begin(115200);
  if(M5.Display.width()<M5.Display.height()) M5.Display.setRotation((M5.Display.getRotation()+1)%4);
  study.storage=nvs=progress.begin("tabword",false);
  // Apply once, before the first visible frame and the native buffer probe.
  // M5.Touch reads through this same display's convertRawXY transform.
  study.rotated=study.rotateNext=nvs && progress.isKey("flip180") && progress.getUChar("flip180",0)==1;
  if(study.rotated)M5.Display.setRotation((M5.Display.getRotation()+2)&3);
  if(M5.Display.width()!=1280 || M5.Display.height()!=720){fail("Requires M5Stack Tab5 1280 x 720");return;}
  M5.Display.fillScreen(TFT_BLACK);
  if((uintptr_t(isle_end)-uintptr_t(isle_blob))!=isle::BookBytes ||
     esp_rom_crc32_le(0,isle_blob,isle::BookBytes)!=isle::BookCRC){
    fail("Word Isle: book CRC failed. Reflash.");return;
  }
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if(!canvas.createSprite(1280,720)){fail("Word Isle: PSRAM unavailable");return;}
  screen.begin();
  ui.blob=isle_blob;
  ui.pixels=static_cast<uint16_t*>(canvas.getBuffer());
  canvas.drawPixel(0,0,uint32_t(0xff0000));
  ui.swap=ui.pixels[0]==0x00f8;
  ui.photo=[](isle::Part a,int x,int y,int w,int h) {
    float zoom=a.offset==isle::cover.offset?1.0f:float(w)/288;
    if(!canvas.drawJpg((a.offset==isle::cover.offset?isle_blob:isle::active.raw)+a.offset,a.size,x,y,w,h,0,0,zoom,zoom))
      Serial.printf("JPEG failed at %lu\n",(unsigned long)a.offset);
  };
  readOptions();
  store.scan(false,scanProgress);
  int last=nvs && progress.isKey("current")?progress.getUChar("current",0):0;
  refreshDay();
  if(nvs&&progress.isKey("pupil"))study.profile=progress.getUChar("pupil",0)%3;
  loadFamilyTime();
  ui.theme(study.dark);
  ui.rect(0,0,1280,720,ui.Base);
  loadAvailable(last%isle::TotalBooks);
  syncBrightness();
  study.rng=esp_random()|1u;
  refreshDay();
  for(auto &b:pcm){
    b=static_cast<int16_t*>(heap_caps_malloc(isle::AudioLimit*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!b) study.audio=false;
  }
  if(study.audio)output.start();
  Serial.printf("Word Isle 3.2.2 | %d cards | CRC OK | touch %d | speaker %d | NVS %d | PSRAM %u free\n",
                isle::active.count,M5.Touch.isEnabled(),study.audio,nvs,ESP.getFreePsram());
  displayFrame();
  Serial.printf("HOME ready | %dx%d | dual=%d | RTC=%d | firstFrame=%d\n",
    M5.Display.width(),M5.Display.height(),int(screen.active()),study.today!=0,
    screen.pixel(160,460)==canvas.readPixel(160,460) &&
    screen.pixel(837,311)==canvas.readPixel(837,311) &&
    screen.pixel(837,311)!=canvas.readPixel(0,0));
  lastInput=accountedAt=millis();
  ready=true;
}
void loop(){
  if(!ready){delay(100);return;}
  routeAudio();
  if(refreshOutput && !dim){
    refreshOutput=false;
    if(study.page!=isle::Books && study.page!=isle::Units && study.page!=isle::Shelf)displayFrame();
  }
  if(usbBooks()){lastInput=accountedAt=millis();return;}
  M5.update();
  auto now=millis();
  accountLearning(now);
  if(!trial && study.daily.blocked() && study.page!=isle::Rest && study.page!=isle::FamilyLink &&
     study.page!=isle::Profiles && study.page!=isle::NoCard && study.page!=isle::Locked)displayFrame();
  static uint32_t poll=0;
  if(now-poll>=20){
    poll=now;voiceLoop();
    bool timed=study.isDrillPage()?study.drillTick(now):
      study.page==isle::GamePlay&&study.gameTick(now);
    if(timed){
      lastInput=now;
      if(study.dirty){saveLesson();study.dirty=false;}
      playSound();displayFrame();
    }
    if(study.voiceRecording || study.linkNote==isle::Study::LinkOn || study.dAuto)lastInput=now;
    if(!study.voiceRecording&&!M5.Speaker.isPlaying(0))history3.flush();
  }
  if(!trial && millis()-lastRtc>60000) {
    uint16_t prev=study.today;
    bool clockWasReady=familyClockReady();
    refreshDay();
    study.daily.calendar(rtcReady?study.today:0);
    if(prev!=study.today || clockWasReady!=familyClockReady()){
      study.rollDay();familyFlushTime();displayFrame();
    }
  }
  static bool consumeRelease=false;
  if(study.page==isle::Locked || consumeRelease){
    int count=0,id=-1;
    bool fresh=false,inside=false;
    for(int i=0;i<M5.Touch.getCount();++i){
      const auto &point=M5.Touch.getDetail(i);
      if(!point.isPressed())continue;
      count++;id=point.id;fresh=point.wasPressed();
      inside=ui.action(point.x,point.y)==isle::UnlockScreen;
    }
    if(count)lastInput=now;
    if(consumeRelease){if(!count)consumeRelease=false;}
    else if(lockedInput(now,count,id,fresh,inside)){
      if(study.page==isle::Locked){
        ui.lockMeter();blit(466,572,348,22);
      }else{
        consumeRelease=true;displayFrame();
      }
    }
    flushOptions();delay(10);return;
  }
  auto t=M5.Touch.getDetail();
  if(t.isPressed())lastInput=now;
  if(t.wasPressed()){
    if(dim){dim=false;syncBrightness();}
    else processTouch(t.x,t.y);
  }
  if(!dim && now-lastInput>120000){dim=true;syncBrightness();}
  flushOptions();
  delay(7);
}
