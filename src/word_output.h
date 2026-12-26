// Original Tab5. Called on the UI task only. The microphone shares I2S0.
// Keep the actual output lifecycle separate from pupil copies used by probes.
struct WordOutput {
  bool bound=false,started=false;
  uint32_t repairs=0,failed=0,plays=0,lastRestart=0;
  uint32_t queuedAt=0;
  uint32_t lastPart=0;
  bool allocated() const {return pcm[0]&&pcm[1]&&pcm[2];}
  bool health() const {
    return started && M5.Speaker.isRunning() && M5.Speaker.getChannelVolume(0)
        && isle::speakerRegisters(M5.In_I2C);
  }
  void stopDriver(){
    monitorOutput=false;
    M5.Speaker.setVolume(0);
    M5.Speaker.stop(0);
    M5.Speaker.end();
    started=false;lastPart=0;
  }
  bool start(bool repair=false){
    if(study.voiceRecording || !allocated())return false;
    if(repair){
      lastRestart=millis();++repairs;
      stopDriver();
    }
    M5.Speaker.setVolume(0);
    started=M5.Speaker.begin() && M5.Speaker.isRunning();
    if(started){
      M5.Speaker.setChannelVolume(0,255);
      if(!bound){headphones.begin();bound=true;}
      // The library enables the PA in begin(). Immediately recheck the jack,
      // even if a later configuration read fails.
      headphones.poll();
      isle::restoreSpeakerPin(M5.In_I2C);
      monitorOutput=true;
    }
    study.audio=started;
    if(started)routeAudio(true);
    else {
      study.routeFault=true;study.routeWaiting=false;
      ++failed;refreshOutput=true;
    }
    return started;
  }
  bool prepare(){
    if(study.voiceRecording || !allocated())return false;
    if(started)routeAudio(true);
    // Never redirect a pending headphone clip to the speaker on disconnect.
    if(started && !headphones.ready())return false;
    bool wasPhone=bound && headphones.connected();
    if(!health()){
      delay(2);
      if(!health()){
        if(repairs && uint32_t(millis()-lastRestart)<1200)return false;
        if(!start(true))return false;
        if(!health()){++failed;M5.Speaker.setVolume(0);return false;}
      }
    }
    study.audio=true;
    routeAudio(true);
    return headphones.ready() && (!wasPhone || headphones.connected()) && study.playbackVolume();
  }
  bool play(const int16_t* samples,size_t count,uint32_t rate){
    if(!samples || !count || !prepare())return false;
    const bool jack=headphones.connected();
    for(int attempt=0;attempt<2;++attempt){
      bool accepted=M5.Speaker.playRaw(samples,count,rate,false,1,0,true);
      if(accepted){
        // A queued clip alone cannot prove that the physical I2S TX started.
        uint32_t t=millis();
        while(I2S0.state.tx_idle && uint32_t(millis()-t)<45){
          routeAudio();
          if(!headphones.ready() || jack!=headphones.connected())return false;
          delay(1);
        }
        if(!I2S0.state.tx_idle){
          ++plays;queuedAt=millis();lastPart=0;
          return true;
        }
      }
      if(attempt || !headphones.ready() || jack!=headphones.connected() ||
         (repairs && uint32_t(millis()-lastRestart)<1200))break;
      if(!start(true) || !prepare() || jack!=headphones.connected())break;
    }
    ++failed;
    M5.Speaker.stop(0);
    return false;
  }
  // An explicit replay after a *finished* clip can recover an analog dropout
  // that has no readable error flag. Rate limit resets during rapid practice.
  void replay(uint32_t part){
    if(!trial && !study.voiceRecording && part && part==lastPart && headphones.amplifier() &&
       study.p.volume && !M5.Speaker.isPlaying(0) &&
       uint32_t(millis()-queuedAt)<7000 && uint32_t(millis()-lastRestart)>=12000){
      start(true);
    }
  }
} output;
