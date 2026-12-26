// Invoked synchronously over the service port. No arbitrary screen or file
// export: frame capture is only available on a freshly initialized test pupil.
struct GameProbe {
  using S=isle::Study;
  unsigned kind,night,shots;
  int taps=0,samples=0,mismatch=0,frames=0,heard=0,questions=0,earned=0;
  int failAt=0;
  uint32_t longest=0;
  bool has(int id){
    for(int i=0;i<ui.nh;i++)if(ui.hit[i].id==id)return true;
    return false;
  }
  bool press(int id){
    if(++taps>130)return false;
    uint32_t t=millis();
    if(!invokeButton(id))return false;
    uint32_t ms=millis()-t;
    if(ms>longest)longest=ms;
    delay(1);
    return true;
  }
  bool panel(){
    for(int y=11;y<720;y+=41)for(int x=13;x<1280;x+=37){
      if(screen.pixel(x,y)!=canvas.readPixel(x,y))++mismatch;
      ++samples;
    }
    ++frames;
    for(int j=0;j<ui.nh;j++){
      auto z=ui.hit[j];
      if(z.x<0||z.y<0||z.x+z.w>1280||z.y+z.h>720||z.w<50||z.h<50 ||
         ui.action(z.x+z.w/2,z.y+z.h/2)!=z.id)return false;
    }
    return !mismatch && ui.night==bool(night);
  }
  // Read every second pixel from the display driver's rotated framebuffer,
  // including the JPEGs actually decoded on the P4. RLE pairs are LE 565.
  bool capture(const char* name){
    if(!shots)return true;
    if(!trial || study.voiceRecording)return false;
    if(study.page==isle::FamilyLink){
      // Only the hard-coded offline test card. Never copy a live access point.
      if(strcmp(study.linkSSID,"WordIsle-DEMO") || strcmp(study.linkKey,"DEMOONLYABC234") ||
         strcmp(study.linkAddress,"http://192.0.2.1") || strcmp(study.linkPin,"00123456"))return false;
    }else if(study.page!=isle::Games && study.page!=isle::GamePlay &&
             study.page!=isle::Island && study.page!=isle::Center && study.page!=isle::Rest &&
             study.page!=isle::Home && study.page!=isle::Options && study.page!=isle::Locked &&
             study.page!=isle::Quiz && study.page!=isle::Detail && study.page!=isle::Spell &&
             study.page!=isle::Books && study.page!=isle::ProgressHub && study.page!=isle::OrientationPage)return false;
    auto *buf=(uint16_t*)isle::Storage::allocate(640*360*4);
    if(!buf)return false;
    size_t n=0;
    for(int y=0;y<720;y+=2){
      for(int x=0;x<1280;x+=2){
        uint16_t c=screen.pixel(x,y);
        if(n && buf[n-1]==c && buf[n-2]<65535)++buf[n-2];
        else{buf[n++]=1;buf[n++]=c;}
      }
      if(!(y%64))delay(1);
    }
    size_t bytes=2*n;
    auto data=(const uint8_t*)buf;
    Serial.printf("SHOT %s %u %08lx\n",name,unsigned(bytes),(unsigned long)isle::Storage::crc(data,bytes));
    size_t sent=0;uint32_t last=millis();
    while(sent<bytes && millis()-last<3000){
      size_t left=bytes-sent;
      size_t count=Serial.write(data+sent,left<1024?left:1024);
      if(count){sent+=count;last=millis();}else delay(1);
    }
    free(buf);
    return sent==bytes;
  }
  bool expire(uint32_t wait){
    uint32_t start=millis();
    if(study.gameTick(start)||study.gameTick(start+wait-1)||!study.gameTick(start+wait))return false;
    playSound();displayFrame();return true;
  }
  bool run(){
    using namespace isle;
    auto &g=study.game;
    const int unit=study.p.unit;
    const bool sound=study.gameAudio();
#define PROBE(expr) do{if(!(expr)){failAt=__LINE__;return false;}}while(false)
    PROBE(press(S::OpenCenter)&&study.page==Center&&panel());
    if(!kind)PROBE(capture("center"));
    PROBE(press(S::Challenges)&&study.page==Games&&panel());
    if(!kind)PROBE(capture("games"));
    PROBE(press(S::GChoose+kind)&&study.page==GamePlay&&unsigned(g.kind)==kind&&g.count>0&&panel());
    if(g.phase==S::GPreview){
      PROBE(night?expire(6000):press(S::GHide));
      PROBE(g.phase==S::GPlay&&panel());
    }
    PROBE(capture("play"));
    questions=g.count;
    for(int j=0;j<questions;++j){
      PROBE(g.solved==j && g.phase==S::GPlay);
      if(g.pairsGame()){
        int k=0;
        while(k<g.count && g.pairs[g.count+k]!=j)++k;
        PROBE(k<g.count);
        if(night&&!j){
          PROBE(press(S::GPick+j)&&press(S::GPick+g.count+(k+1)%g.count));
          PROBE(g.phase==S::GMismatch&&!has(S::GPick)&&panel());
          PROBE(expire(1450)&&g.first==-1&&g.other==-1);
        }
        PROBE(press(S::GPick+j)&&press(S::GPick+g.count+k)&&g.complete(j));
      }else{
        const bool listen=kind!=S::GBeacon || j%2==0;
        PROBE(has(S::GListen)==(sound&&listen));
        // Exercise the last lighthouse prompt as well as ordinary first prompts.
        if(sound && (kind==S::GBeacon ? j==4 : j==0)){
          M5.Speaker.stop(0);
          PROBE(press(S::GListen)&&speakerCycle());
          ++heard;
        }
        if(kind==S::GBoat){
          const char* word=active.rows[g.ids[j]].word;
          if(night&&!j){
            int k=0;while(k<g.size && g.chars[k]==lower(word[0]))++k;
            PROBE(k<g.size&&press(S::GPick+k)&&g.built==0&&!g.used&&g.flash==k);
            PROBE(expire(850)&&g.flash==-1&&press(S::GHelp)&&g.hint>=0);
          }
          for(int step=0;step<g.size;step++){
            int k=0;
            while(k<g.size&&((g.used&(1u<<k))||g.chars[k]!=lower(word[step])))++k;
            PROBE(k<g.size&&press(S::GPick+k)&&g.built==step+1&&!has(S::GPick+k));
          }
        }else{
          if(night&&!j){
            int wrong=(g.answer+1)%g.choices;
            PROBE(press(S::GPick+wrong)&&g.flash==wrong&&!has(S::GPick+wrong));
            PROBE(press(S::GHelp)&&g.hint==g.answer&&panel());
          }
          PROBE(press(S::GPick+g.answer));
        }
      }
      PROBE(g.solved==j+1&&panel());
      if(g.phase==S::GAnswer)PROBE(press(S::GNext));
    }
    earned=g.earned;
    PROBE(g.phase==S::GDone&&g.done()&&g.reported==(1u<<questions)-1);
    PROBE(study.stats.total==unsigned(questions)&&earned==questions-int(night)&&study.stats.stars==unsigned(earned));
    PROBE(!study.p.cursor(false,unit)&&!study.p.cursor(true,unit)&&panel());
    if(kind==S::GBeacon)PROBE(capture("result"));
    if(night){
      PROBE(press(S::GRestart)&&g.solved==0&&g.earned==0&&g.reported==0&&panel());
      PROBE(press(Back)&&study.page==Games&&press(S::GIsland));
    }else PROBE(press(S::GIsland));
    PROBE(study.page==Island&&panel());
    if(kind==S::GBeacon)PROBE(capture("island"));
    PROBE(press(Back)&&study.page==Center&&press(Back)&&study.page==Home&&panel());
    return true;
#undef PROBE
  }
};
void testGame(unsigned kind,unsigned night,unsigned shots){
  using namespace isle;
  if(trial||study.page!=Home||kind>=Study::GCount||night>1||shots>1){Serial.println("WI2 ERROR BUSY");return;}
  flushOptions(true);
  if(options.pending||!history3.flush(true)||!history3.read(study.profile,history3.seq&1?'a':'b')||
     history3.buf->generation!=history3.seq){Serial.println("WI2 ERROR STATE");return;}
  auto crc=history3.buf->crc;
  auto saved=new(std::nothrow) Study(study);
  auto scratch=new(std::nothrow) Study();
  if(!saved || !scratch){delete saved;delete scratch;Serial.println("WI2 ERROR MEMORY");return;}
  trial=true;
  M5.Speaker.stop(0);
  study=*scratch;delete scratch;
  study.today=saved->today;
  study.page=Home;study.dark=night;
  study.p.unit=active.lengths[saved->p.unit]>=10?saved->p.unit:0;
  study.rng=30103+kind*31+night;
  study.audio=saved->audio;
  study.p.volume=night?0:smaller(saved->p.volume,26);
  study.phonesVolume=night?0:smaller(saved->phonesVolume,12);
  routeAudio(true);displayFrame();
  GameProbe probe{kind,night,shots};
  bool ok=probe.run();
  M5.Speaker.stop(0);
  study=*saved;delete saved;trial=false;
  syncBrightness();routeAudio(true);displayFrame();
  bool same=history3.read(study.profile,history3.seq&1?'a':'b')&&history3.buf->crc==crc&&!history3.pending;
  Serial.printf("WI2 PLAY pass=%d kind=%u dark=%u words=%d stars=%d taps=%d frames=%d pixels=%d missed=%d replay=%d max_ms=%u state=%d line=%d\n",
    ok&&same,kind,night,probe.questions,probe.earned,probe.taps,probe.frames,probe.samples,
    probe.mismatch,probe.heard,unsigned(probe.longest),same,probe.failAt);
}
// Report only integrity information for the active book and pupil. No card
// contents or voice data are transferred.
void verifyStudyFile(){
  using namespace isle;
  uint8_t hash[32];
  bool course=mbedtls_sha256(active.raw,active.bytes,hash,0)==0 &&
    !memcmp(hash,BookHashes[active.id],sizeof hash);
  bool ok=!trial&&history3.flush(true)&&history3.read(study.profile,history3.seq&1?'a':'b')&&
    history3.buf->generation==history3.seq;
  Serial.printf("WI2 STATE pass=%d id=%d course=%d profile=%d seq=%u file=%08x memory=%08x stats=%08x largest=%u slot=%08x build=%u\n",
    ok&&course,active.id,course,study.profile+1,unsigned(history3.seq),ok?unsigned(history3.buf->crc):0u,
    unsigned(Storage::crc((const uint8_t*)&study.p,sizeof study.p)),
    unsigned(Storage::crc((const uint8_t*)&study.stats,sizeof study.stats)),
    unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),unsigned(esp_ota_get_running_partition()->address),unsigned(ReleaseID));
}
