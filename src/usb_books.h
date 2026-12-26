// Included inside the application namespace. Only fixed book slots are accessible.
// One request at a time, stop-and-wait packets. An interrupted USB transfer never
// opens a file. SD staging happens only after validation of the whole RAM image.
void statusLine(){
  using namespace isle;
  Serial.printf("WI2 INFO sd=%d counts=%d,%d,%d,%d active=%d unit=%d saved=%d seen=%d volume=%d audio=%d touch=%d nvs=%d psram=%u heap=%u stack=%u jack=%d amp=%d route=%d hpvol=%d dark=%d light=%d\n",
    library.mounted,library.counts[0],library.counts[1],library.counts[2],library.counts[3],
    active.id,study.p.unit,study.total(),study.seen(study.p.unit),study.p.volume,study.audio,
    M5.Touch.isEnabled(),nvs,ESP.getFreePsram(),ESP.getFreeHeap(),unsigned(uxTaskGetStackHighWaterMark(nullptr)),headphones.connected(),headphones.amplifier(),headphones.ready(),study.phonesVolume,study.dark,study.p.light);
}
bool getPayload(uint8_t *out,size_t n){
  uint32_t last=millis();
  while(n){
    size_t got=Serial.read(out,n);
    if(got>n)return false;
    if(got){out+=got;n-=got;last=millis();}
    else if(millis()-last>4500)return false;
    else delay(1);
  }
  return true;
}
void syncMeter(int pct){ checkMeter(pct,pct<70?"正在同步教材":pct<88?"正在写入教材":pct<100?"正在检查教材":"准备就绪"); }
void transferBook(unsigned slot,unsigned len,unsigned hash){
  using namespace isle;
  if(!library.mounted || slot>=TotalBooks || len<sizeof(PackHeader) || len>PackLimit){
    Serial.println("WI2 ERROR PARAMETERS");return;
  }
  if(!history3.flush(true)){Serial.println("WI2 ERROR HISTORY");return;}
  auto data=Storage::allocate(len);
  if(!data){Serial.println("WI2 ERROR PSRAM");return;}
  M5.Speaker.stop(0);
  syncMeter(0);int shown=0;
  const char *error=nullptr;int bad=0;
  for(unsigned pos=0;pos<len;){
    unsigned n=len-pos>8192?8192:len-pos,check=0;
    Serial.printf("WI2 NEXT %u %u\n",pos,n);
    if(!getPayload((uint8_t*)&check,4) || !getPayload(data+pos,n)){error="TIMEOUT";break;}
    if(Storage::crc(data+pos,n)!=check){if(++bad>3){error="CRC";break;}continue;}
    pos+=n;
    int pct=unsigned(70ull*pos/len);
    if(pct>=shown+5 || pos==len){shown=pct;syncMeter(pct);}
  }
  if(!error && Storage::crc(data,len)!=hash)error="CHECKSUM";
  if(!error)error=store.install(slot,data,len,syncMeter);
  if(!error && study.page==Books)history3.overview();
  free(data);
  if(!error && (!active.raw||active.id==int(slot))){
    if(!chooseVolume(slot,true))error="RELOAD";
  }
  displayFrame();
  if(error)Serial.printf("WI2 ERROR %s\n",error);
  else Serial.printf("WI2 STORED %u %u %08x\n",slot,len,hash);
}
// The local USB updater and the paired phone portal share exactly the same
// public key, version policy and inactive-slot commit implementation.
void wiredOTA(unsigned len){
  if(len<4096||len>0x7e0000+80 || trial){Serial.println("WI2 ERROR SIZE");return;}
  auto b=isle::Storage::allocate(len);
  if(!b){Serial.println("WI2 ERROR MEMORY");return;}
  M5.Speaker.stop(0);flushOptions(true);
  bool ok=true;
  for(unsigned i=0;i<len&&ok;){
    unsigned n=isle::smaller(8192,len-i),crc=0;
    Serial.printf("WI2 NEXT %u %u\n",i,n);
    ok=getPayload((uint8_t*)&crc,4)&&getPayload(b+i,n)&&isle::Storage::crc(b+i,n)==crc;
    i+=n;
  }
  ok=ok&&installOTA(b,len);
  free(b);
  if(!ok){Serial.println("WI2 ERROR UPDATE");return;}
  Serial.println("WI2 COMMITTED");Serial.flush();delay(500);ESP.restart();
}
bool invokeButton(int action){
  for(int j=0;j<ui.nh;j++)if(ui.hit[j].id==action){
    auto z=ui.hit[j];int x=z.x+z.w/2,y=z.y+z.h/2;
    if(ui.action(x,y)!=action)return false;
    processTouch(x,y);return true;
  }
  return false;
}
bool speakerCycle(){
  if(!study.audio || !study.playbackVolume() || !headphones.ready())return false;
  uint32_t start=millis();bool playing=false;
  while(millis()-start<6500){
    routeAudio();
    if(M5.Speaker.isPlaying(0))playing=true;
    else if(playing)return true;
    delay(4);
  }
  return false;
}
void verifyCourse(){
  using namespace isle;
  auto saved=new(std::nothrow) Study(study);
  if(!saved){Serial.println("WI2 ERROR MEMORY");return;}
  trial=true;
  M5.Speaker.stop(0);delay(60);
  int images=0,voices=0,choices=0,spelled=0;uint32_t hash=0;
  study.p=Progress{};
  study.p.volume=saved->p.volume>70?70:saved->p.volume;
  routeAudio(true);
  checkMeter(0);int shown=0;
  for(int i=0;i<active.count;i++){
    routeAudio();
    const auto &c=active.rows[i];
    if(canvas.drawJpg(active.raw+c.image.offset,c.image.size,0,0,288,288))images++;
    for(auto part:{c.voice,c.sentence}){
      if(part.size>AudioLimit/2 || part.offset+part.size>active.bytes)continue;
      decodeVoice(active.raw+part.offset,part.size,pcm[0]);
      int peak=0;
      for(unsigned k=0;k<part.size*2;k++)peak=larger(peak,abs(int(pcm[0][k])));
      if(peak>800)voices++;
      hash=esp_rom_crc32_le(hash,(uint8_t*)pcm[0],part.size*4);
    }
    study.q[0]=i;study.step=0;study.mode=Course;study.length=1;study.enter();
    bool ok=study.page==Quiz && study.options[study.answer]==i;
    for(int k=0;k<4;k++)for(int j=0;j<k;j++)if(clash(study.options[k],study.options[j]))ok=false;
    if(ok)choices++;
    study.spelling();
    for(int k=0;k<study.need;k++)study.tap(Letter+study.expect[k]-'a');
    study.tap(Check);if(study.verdict==1&&study.need>0)spelled++;
    int pct=100*(i+1)/active.count;
    if(pct>=shown+5 || pct==100){shown=pct;checkMeter(pct);}
    if(!(i%16))delay(1);
  }
  study.page=Home;study.p.automatic=0;study.sound=Quiet;displayFrame();
  bool flow=invokeButton(BookList) && study.page==Books && invokeButton(ChooseBook+active.id) &&
      study.page==Units && invokeButton(Pick+active.lessons-1) && study.page==Home &&
      invokeButton(StudyNow) && study.page==Quiz;
  bool word=flow&&invokeButton(Replay)&&speakerCycle();
  flow=flow && invokeButton(Choice+(study.answer+1)%4) && study.page==Detail && study.p.rec[study.id()].saved;
  bool sentence=flow&&invokeButton(HearExample)&&speakerCycle();
  int diff=0,samples=0;
  for(int y=11;y<720;y+=41) for(int x=13;x<1280;x+=37){
    if(screen.pixel(x,y)!=canvas.readPixel(x,y))diff++;
    samples++;
  }
  flow=flow && invokeButton(ToSpell) && study.page==Spell && invokeButton(Hint)
    && invokeButton(Reveal) && study.verdict<0 && invokeButton(Again) && study.verdict==0;
  M5.Speaker.stop(0);
  study=*saved;delete saved;trial=false;
  routeAudio(true);displayFrame();
  Serial.printf("WI2 CHECK id=%d images=%d audio=%d choices=%d spelling=%d pcm=%08lx flow=%d word=%d sentence=%d frame=%d/%d\n",
    active.id,images,voices,choices,spelled,(unsigned long)hash,flow,word,sentence,samples-diff,samples);
}
// Read physical jack/codec registers and exercise the PA mute bit only
// while idle. Never override the route the jack selects on restoration.
void routeTest(){
  routeAudio(true);
  if(!headphones.ready() || M5.Speaker.isPlaying(0)){
    Serial.println("WI2 ERROR ROUTE_BUSY");return;
  }
  auto &bus=M5.In_I2C;
  uint8_t hp=0,original=0,gate=0,after=0,dac=0,left=0,right=0;
  auto read=[&](uint8_t dev,uint8_t reg,uint8_t &out){
    return bus.readRegister(dev,reg,&out,1,400000);
  };
  bool ok=read(0x43,15,hp)&&read(0x43,5,original)
       &&read(0x10,4,dac)&&read(0x10,46,left)&&read(0x10,47,right);
  if(ok)ok=bus.bitOff(0x43,5,2,400000) && read(0x43,5,gate) && gate==(original&~2);
  routeAudio(true);
  ok=read(0x43,5,after)&&ok&&headphones.ready() && bool(after&2)==headphones.amplifier()
    && (original&~2)==(after&~2) && bool(hp&128)==headphones.connected();
  Serial.printf("WI2 ROUTE pass=%d jack=%d before=%d muted=%d after=%d dac=%02x left=%02x right=%02x\n",
    ok,!!(hp&128),!!(original&2),!!(gate&2),!!(after&2),dac,left,right);
}
// Exercise the production hit targets, driver and display while keeping the
// user's book, bookmarks, volume, theme and backlight level intact.
void panelTest(){
  using namespace isle;
  auto saved=new(std::nothrow) Study(study);
  if(!saved){Serial.println("WI2 ERROR MEMORY");return;}
  trial=true;
  M5.Speaker.stop(0);
  study.page=Home;study.p.volume=0;study.phonesVolume=0;study.sound=Quiet;
  study.p.automatic=0;
  displayFrame();
  int right=0,samples=0,changed=0;
  auto sample=[&](int x,int y){
    ++samples;
    if(screen.pixel(x,y)==canvas.readPixel(x,y))++right;
  };
  auto checkMeter=[&](){
    for(int y=254;y<311;y+=6) for(int x=752;x<1098;x+=6)sample(x,y);
    for(int x=771;x<988;x++)sample(x,281);
    sample(53,50);sample(1079,381);sample(869,181);
  };
  const bool initial=study.dark;
  const int start=study.p.light;
  int shift=start>220?-20:20;
  auto dir=shift>0?Brighter:Dimmer;
  auto reverse=shift>0?Dimmer:Brighter;
  bool theme=invokeButton(Settings)&&study.page==Options&&invokeButton(FlipDark)
    && study.dark!=initial && ui.night==study.dark && bool(packedOptions()&DarkBit)==study.dark;
  uint16_t line[217];
  for(int i=0;i<217;i++)line[i]=canvas.readPixel(771+i,281);
  auto before=micros();
  bool light=invokeButton(dir) && study.p.light==start+shift && M5.Display.getBrightness()==study.p.light;
  uint32_t duration=micros()-before;
  for(int i=0;i<217;i++)changed+=line[i]!=canvas.readPixel(771+i,281);
  checkMeter();
  light=light && invokeButton(reverse) && study.p.light==start && M5.Display.getBrightness()==start;
  checkMeter();
  theme=theme && invokeButton(FlipDark)&&study.dark==initial&&ui.night==initial&&invokeButton(Back);
  int u=study.p.unit,j=(u+1)%active.lessons,index=active.starts[j],offset=study.p.cursor(true,u);
  study.p.rec[index].saved=false;
  bool shelf=invokeButton(Favorites)&&invokeButton(AddWords)&&invokeButton(ShelfUnit+j)
    && invokeButton(ToggleSaved+index)&&study.p.rec[index].saved&&invokeButton(FinishShelf)
    && invokeButton(RemoveSaved+index)&&!study.p.rec[index].saved&&invokeButton(UndoRemove)
    && study.p.rec[index].saved && invokeButton(Back) && study.p.unit==u && study.p.cursor(true,u)==offset;
  bool drill=invokeButton(Practice)&&study.page==Spell&&study.mode==Dictate
    && study.id()==active.starts[u]+offset && study.length==smaller(Batch,active.lengths[u]-offset);
  for(int k=0;k<study.length;k++)drill=drill&&active.rows[study.q[k]].unit==u;
  study=*saved;delete saved;trial=false;
  syncBrightness();routeAudio(true);displayFrame();
  bool pass=theme&&light&&changed>=20&&right==samples&&shelf&&drill;
  Serial.printf("WI2 PANEL pass=%d theme=%d light=%d rail=%d meter=%d/%d redraw_us=%lu shelf=%d drill=%d restored=%d\n",
    pass,theme,light,changed,right,samples,(unsigned long)duration,shelf,drill,M5.Display.getBrightness());
}
#include "verify_output.h"
#include "verify3.h"
#include "verify_games.h"
#include "verify_tune.h"
void testParentScreen();
bool usbBooks(){
  static char line[86];static unsigned used=0;
  while(Serial.available()){
    int c=Serial.read();if(c<0)break;
    if(c=='\r')continue;
    if(c!='\n'){if(used+1<sizeof line)line[used++]=char(c);else used=0;continue;}
    line[used]=0;used=0;
    if(strncmp(line,"WI2 ",4))continue;
    if(study.page==isle::Locked){Serial.println("WI2 ERROR BUSY");return true;}
    // Rendering a trial page would discard the pupil's pending undo.
    if(study.page==isle::ProgressHub){
      if(strcmp(line,"WI2 INFO")&&strcmp(line,"WI2 SPACE")&&strcmp(line,"WI2 ENGINE")){
        Serial.println("WI2 ERROR BUSY");return true;
      }
    }else if(dim){dim=false;syncBrightness();}
    if(study.page==isle::VoiceLab||study.page==isle::FamilyLink){Serial.println("WI2 ERROR BUSY");return true;}
    unsigned id,len,hash;
    if(!strcmp(line,"WI2 INFO"))statusLine();
    else if(sscanf(line,"WI2 UPGRADE %u",&len)==1)wiredOTA(len);
    else if(!strcmp(line,"WI2 SPACE")){
      uint64_t total=isle::library.mounted?SD.totalBytes():0,used=total?SD.usedBytes():0;
      Serial.printf("WI2 SPACE total=%llu used=%llu free=%llu\n",total,used,total>used?total-used:0ULL);
    }
    else if(!strcmp(line,"WI2 ENGINE"))outputStatus();
    else if(!strcmp(line,"WI2 ORIENT"))orientationStatus();
    else if(!strcmp(line,"WI2 ORIENT 0"))orientationStatus(0);
    else if(!strcmp(line,"WI2 ORIENT 1"))orientationStatus(1);
    else if(!strcmp(line,"WI2 FRAME"))verifyDisplay();
    else if(isle::active.raw && !strcmp(line,"WI2 RESCUE"))verifyRecovery();
    else if(!strcmp(line,"WI2 ROUTE"))routeTest();
    else if(isle::active.raw&&!strcmp(line,"WI2 PANEL"))panelTest();
    else if(!strcmp(line,"WI2 SCAN")){store.scan(true,scanProgress);if(study.page==isle::Books)history3.overview();displayFrame();statusLine();}
    else if(!isle::active.raw && strncmp(line,"WI2 PUT ",8)!=0){Serial.println("WI2 ERROR NO_BOOK");}
    else if(!strcmp(line,"WI2 V3"))test3();
    else if(!strcmp(line,"WI2 STATE"))verifyStudyFile();
    else if(!strcmp(line,"WI2 PARENT"))testParentScreen();
    else if(!strcmp(line,"WI2 TUNE"))testTune();
    else if(sscanf(line,"WI2 PLAY %u %u %u",&id,&len,&hash)==3)testGame(id,len,hash);
    else if(sscanf(line,"WI2 SIGN %u %u",&id,&len)==2)verifyInstalled3(id,len);
    else if(!strcmp(line,"WI2 CODEC")||!strcmp(line,"WI2 RADIO")){
      trial=true;
      bool ok=!strcmp(line,"WI2 CODEC")?voiceProbe():familyProbe();
      trial=false;routeAudio(true);displayFrame();
      Serial.printf("%s pass=%d\n",line,ok);
    }
    else if(!strcmp(line,"WI2 CHECK")&&pcm[0])verifyCourse();
    else if(sscanf(line,"WI2 PUT %u %u %x",&id,&len,&hash)==3)transferBook(id,len,hash);
    else if(sscanf(line,"WI2 OPEN %u",&id)==1 && id<isle::TotalBooks){
      study.page=isle::Home;displayFrame();
      bool ok=invokeButton(isle::BookList)&&
        invokeButton(isle::ChooseBook+id)&&isle::active.id==int(id)
        && study.page==isle::Units && invokeButton(isle::Back);
      if(ok)statusLine();else Serial.println("WI2 ERROR OPEN");
    }else Serial.println("WI2 ERROR REQUEST");
    return true;
  }
  return false;
}
