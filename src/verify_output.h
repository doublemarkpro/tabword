// Service port. Fixed diagnostics only, with no microphone capture or access
// to arbitrary registers, screen content, pupil names or individual answers.
void outputStatus(){
  auto read=[](uint8_t addr,uint8_t reg)->unsigned {
    uint8_t data=0;
    return M5.In_I2C.readRegister(addr,reg,&data,1,400000)?data:256;
  };
  bool live=M5.Speaker.isRunning();
  bool ok=output.health() && headphones.ready();
  Serial.printf("WI2 ENGINE pass=%d audio=%d running=%d idle=%d volume=%u channel=%u phones=%d amp=%d dir=%02x hiz=%02x regs=",
    ok,study.audio,live,live?int(I2S0.state.tx_idle):-1,M5.Speaker.getVolume(),M5.Speaker.getChannelVolume(0),
    headphones.connected(),headphones.amplifier(),read(0x43,3),read(0x43,7));
  for(int reg:{2,4,23,25,26,27,39,42,46,47})Serial.printf("%02x",read(0x10,reg));
  Serial.printf(" plays=%u recoveries=%u failed=%u dual=%d frames=%u flips=%u ppa=%u timeout=%u errors=%u avg_us=%u max_us=%u copy_us=%u\n",
    output.plays,output.repairs,output.failed,screen.active(),screen.frames(),screen.flips,screen.accelerated,screen.timeouts,screen.errors,
    screen.flips?uint32_t(screen.totalUs/screen.flips):0,screen.worstUs,screen.copyUs);
}
// Submit the same full scene twice, sample both native pages independently.
void verifyDisplay(){
  if(study.page!=isle::Home || trial || !screen.active()){Serial.println("WI2 FRAME pass=0");return;}
  unsigned start=screen.flips,missed=0;
  for(unsigned page=0;page<2;++page){
    displayFrame();
    for(int x=0;x<1280;++x){
      for(int y=0;y<720;++y){
        uint16_t expected=ui.pixels[y*1280+x];
        if(ui.swap)expected=__builtin_bswap16(expected);
        if(expected!=screen.pixel(x,y))++missed;
      }
      if(!(x%64)){routeAudio();delay(1);}
    }
  }
  Serial.printf("WI2 FRAME pass=%d pixels=1843200 missed=%u flips=%u\n",
    !missed&&screen.flips==start+2&&!screen.timeouts&&!screen.errors,missed,screen.flips-start);
}
void verifyRecovery(){
  using namespace isle;
  if(study.page!=Home || trial || study.voiceRecording || M5.Speaker.isPlaying(0) ||
     !headphones.amplifier() || !study.p.volume || !output.allocated()){
    Serial.println("WI2 ERROR BUSY");return;
  }
  auto *saved=new(std::nothrow) Study(study);
  if(!saved){Serial.println("WI2 ERROR MEMORY");return;}
  trial=true;
  study.p.volume=smaller(100,study.p.volume);
  study.phonesVolume=0;
  study.p.automatic=0;
  study.sound=Quiet;
  routeAudio(true);
  bool ready=invokeButton(Settings) && study.page==Options;
  auto n=output.repairs;
  // Reproduce a stopped I2S worker after an interrupted recording transition.
  output.stopDriver();study.audio=false;
  delay(10);
  study.q[0]=active.starts[study.p.unit];study.step=0;study.sound=Word;
  playSound();
  bool automatic=output.repairs==n+1 && output.health() && speakerCycle();
  bool manual=ready && invokeButton(RestartAudio) && output.repairs==n+2 && output.health() && speakerCycle();
  M5.Speaker.stop(0);
  if(!output.started)output.start(true);
  study=*saved;delete saved;
  trial=false;study.audio=output.started;
  routeAudio(true);displayFrame();
  Serial.printf("WI2 RESCUE pass=%d automatic=%d manual=%d done=%u\n",automatic&&manual,automatic,manual,output.repairs-n);
}
