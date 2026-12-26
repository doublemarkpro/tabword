// Included inside the application namespace after connect3.h.
// Both codecs use I2S0. Only explicit Record queues microphone samples.
struct VoiceSession {
  using S=isle::Study;
  static constexpr int Rate=16000, Chunk=2400, Chunks=54;
  int16_t *model=nullptr,*take=nullptr;
  int modelN=0,takeN=0,sent=0,limit=0;
  uint32_t started=0;
  bool mic=false,playing=false;

  // DC-resistant 20 ms amplitude envelope. Trim quiet ends for both duration
  // and normalized comparison. This measures timing, never pronunciation.
  static int envelope(const int16_t *x,int n,uint8_t *out){
    constexpr int Frame=Rate/50;
    uint16_t e[(Chunks*Chunk)/Frame]={};
    const int frames=isle::smaller(n/Frame,sizeof(e)/sizeof(*e));
    int peak=0,low=65535,window=0;
    memset(out,0,S::WaveBars);
    for(int i=0;i<frames;++i){
      int mean=0,mag=0;
      for(int j=0;j<Frame;++j)mean+=x[j];
      mean/=Frame;
      for(int j=0;j<Frame;++j)mag+=abs(int(x[j])-mean);
      x+=Frame;
      e[i]=mag/Frame;
      // A tap or a codec startup click can dwarf a whole spoken word.
      // Require two adjacent frames, and estimate background over 100 ms.
      if(i)peak=isle::larger(peak,isle::smaller(e[i-1],e[i]));
      window+=e[i];
      if(i>=5)window-=e[i-5];
      if(i>=4)low=isle::smaller(low,window/5);
    }
    if(peak<110 || (frames>=12 && low*100>peak*72))return 0;
    const int floor=isle::larger(isle::larger(50,peak/12),isle::smaller(peak/4,low*2));
    int first=frames,last=-1,spoken=0;
    for(int i=0;i<frames;++i)if(e[i]>=floor &&
        ((i>0 && e[i-1]>=floor) || (i+1<frames && e[i+1]>=floor))){
      first=isle::smaller(first,i);last=i;++spoken;
    }
    if(spoken<5)return 0;
    int span=last-first+1;
    for(int i=0;i<S::WaveBars;++i){
      int lo=first+i*span/S::WaveBars;
      int hi=first+(i+1)*span/S::WaveBars,amp=0;
      for(int j=lo;j<isle::larger(lo+1,hi);++j)amp=isle::larger(amp,e[j]);
      out[i]=isle::smaller(100,amp*100/peak);
    }
    return span*20;
  }
  static S::VoiceNote timing(int modelMs,const uint8_t *reference,int ownMs,const uint8_t *recorded){
    int error=0;
    for(int i=0;i<S::WaveBars;++i)error+=abs(reference[i]-recorded[i]);
    return !ownMs?S::VSoft:!modelMs?S::VRepeat:
      ownMs*100<modelMs*68?S::VShort:
      ownMs*100>modelMs*150?S::VLong:
      error<25*S::WaveBars?S::VClose:S::VRepeat;
  }
  void compare(){
    study.ownMs=envelope(take,takeN,study.ownWave);
    study.voiceNote=timing(study.modelMs,study.modelWave,study.ownMs,study.ownWave);
  }
  void restore(){
    if(mic){M5.Mic.end();mic=false;}
    study.voiceRecording=false;
    const bool ok=M5.Speaker.begin();
    monitorOutput=ok;
    study.audio=ok&&pcm[0]&&pcm[1]&&pcm[2];
    if(ok){M5.Speaker.setVolume(0);routeAudio(true);}
  }
  void halt(){
    if(!playing)return;
    M5.Speaker.stop(0);
    uint32_t t=millis();
    while(M5.Speaker.isPlaying(0)&&millis()-t<100)delay(1);
    // Never reuse a DMA source if a stalled output worker is still reading.
    if(M5.Speaker.isPlaying(0)){M5.Speaker.end();restore();}
    playing=false;
  }
  void forget(){
    halt();
    if(mic)restore();
    if(take){
      // Ensure the compiler cannot elide the wipe before free().
      for(volatile int16_t *p=take;p<take+Chunks*Chunk;++p)*p=0;
      free(take);take=nullptr;
    }
    free(model);model=nullptr;
    modelN=takeN=0;study.voiceHasTake=false;
    memset(study.ownWave,0,sizeof study.ownWave);
    study.ownMs=study.recordedMs=0;
  }
  void selectClip(bool sentence){
    forget();
    study.voiceSentence=sentence;study.modelMs=0;study.voiceNote=S::VError;
    memset(study.modelWave,0,sizeof study.modelWave);
    if(study.voiceIndex<0 || study.voiceIndex>=isle::active.count)return;
    const auto& c=isle::active.rows[study.voiceIndex];
    auto part=sentence?c.sentence:c.voice;
    if(!part.size || part.size>isle::AudioLimit/2 || part.offset>isle::active.bytes ||
       part.size>isle::active.bytes-part.offset)return;
    model=reinterpret_cast<int16_t*>(isle::Storage::allocate(part.size*4));
    if(!model)return;
    modelN=part.size*2;
    decodeVoice(isle::active.raw+part.offset,part.size,model);
    study.modelMs=envelope(model,modelN,study.modelWave);
    study.voiceNote=S::VGuide;
  }
  void listen(bool mine){
    halt();
    const auto* samples=mine?take:model;
    int n=mine?takeN:modelN;
    routeAudio(true);
    if(!study.playbackVolume()){study.voiceNote=S::VMuted;return;}
    if(!n || !samples || !study.audio || !headphones.ready() ||
       !M5.Speaker.playRaw(samples,n,Rate,false,1,0,true)){
      study.voiceNote=S::VError;return;
    }
    playing=true;
    if(study.voiceNote==S::VMuted || study.voiceNote==S::VError)study.voiceNote=S::VGuide;
  }
  void record(){
    if(trial || !model){study.voiceNote=S::VError;return;}
    halt();
    if(!take)take=reinterpret_cast<int16_t*>(isle::Storage::allocate(Chunks*Chunk*sizeof(int16_t)));
    if(!take){study.voiceNote=S::VError;return;}
    memset(take,0,Chunks*Chunk*sizeof(int16_t));
    takeN=sent=0;study.voiceHasTake=false;
    study.ownMs=study.recordedMs=0;
    memset(study.ownWave,0,sizeof study.ownWave);
    limit=study.voiceSentence?Chunks:27;
    study.recordLimitMs=limit*Chunk/16;
    monitorOutput=false;
    M5.Speaker.stop(0);M5.Speaker.end();
    M5.Mic.setSampleRate(Rate);
    mic=true;
    if(!M5.Mic.begin()){restore();study.voiceNote=S::VError;return;}
    study.voiceRecording=true;study.voiceNote=S::VBusy;started=millis();
  }
  bool pump(bool stop){
    // Each slot owns a disjoint region. Read only completed requests, and
    // end the task before releasing the buffer on stop, error or page exit.
    int pending=M5.Mic.isRecording();
    int done=sent-pending;
    bool failed=millis()-started>uint32_t(study.recordLimitMs+1600);
    if(!failed && !stop && done<limit){
      while(sent<limit && pending<2){
        if(!M5.Mic.record(take+sent*Chunk,Chunk,Rate,false)){failed=true;break;}
        ++sent;++pending;
      }
    }
    if(stop || failed || done>=limit){
      restore();
      takeN=failed?0:done*Chunk;
      study.voiceHasTake=takeN>0;
      if(failed)study.voiceNote=S::VError;
      else compare();
      return true;
    }
    if(done*Chunk/16>=study.recordedMs+300){
      study.recordedMs=done*Chunk/16;
      envelope(take,done*Chunk,study.ownWave);
      return true;
    }
    return false;
  }
  void tick(){
    if(study.page!=isle::VoiceLab){
      if(mic || model || take)forget();
      return;
    }
    int action=study.voiceRequest;study.voiceRequest=0;
    switch(action){
      case S::VoiceWord:case S::VoiceSentence:selectClip(action==S::VoiceSentence);break;
      case S::VoiceModel:case S::VoiceMine:listen(action==S::VoiceMine);break;
      case S::VoiceRecord:record();break;
    }
    bool draw=mic && pump(action==S::VoiceStop);
    if(action || draw)displayFrame();
  }
} voiceSession;

void voiceLoop(){
  voiceSession.tick();
  familyLoop();
}

// Explicit board diagnostics only. No recording request or sample buffer
// is ever submitted to the microphone. All analysis here is synthetic.
bool voiceProbe(){
  using V=VoiceSession;
  using S=isle::Study;
  if(!trial || !study.audio || voiceSession.mic || voiceSession.model ||
     familyServer.running || M5.Mic.isRecording())return false;
  monitorOutput=false;
  M5.Speaker.stop(0);M5.Speaker.end();
  M5.Mic.setSampleRate(V::Rate);
  bool ok=M5.Mic.begin() && !M5.Mic.isRecording();
  M5.Mic.end();
  voiceSession.restore();
  if(!ok || !study.audio || !headphones.ready())return false;
  constexpr int n=320*12;
  auto x=reinterpret_cast<int16_t*>(isle::Storage::allocate(n*sizeof(int16_t)));
  if(!x)return false;
  uint8_t ref[S::WaveBars],mine[S::WaveBars];
  memset(x,0,n*sizeof(int16_t));
  ok=V::envelope(x,n,ref)==0;
  for(int i=320;i<n-320;i++)x[i]=(i&1?1:-1)*(600+200*(i/320));
  int model=V::envelope(x,n,ref);
  for(int i=0;i<n;i++)x[i]/=2;
  int recorded=V::envelope(x,n,mine);
  free(x);
  return ok && model==200 && recorded==200 &&
      V::timing(model,ref,recorded,mine)==S::VClose &&
      V::timing(model,ref,100,mine)==S::VShort &&
      V::timing(model,ref,400,mine)==S::VLong &&
      V::timing(model,ref,0,mine)==S::VSoft;
}
