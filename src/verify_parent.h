// Serial regression of the physical display, independent of the live hotspot.
// Never enable a radio, change real settings or read the active pupil's cards.
void testParentScreen(){
  using namespace isle;
  if(trial || study.page!=Home || familyServer.running || study.voiceRecording){
    Serial.println("WI2 ERROR BUSY");return;
  }
  flushOptions(true);
  if(options.pending || !history3.flush(true)){Serial.println("WI2 ERROR STATE");return;}
  auto saved=new(std::nothrow) Study(study);
  auto temp=new(std::nothrow) Study();
  if(!saved||!temp){delete saved;delete temp;Serial.println("WI2 ERROR MEMORY");return;}
  trial=true;
  M5.Speaker.stop(0);
  study=*temp;delete temp;
  study.today=9500;study.rollDay();
  study.dark=false;study.page=Home;study.p.volume=0;
  GameProbe probe{0,0,1};
  displayFrame();
  bool ok=probe.press(Study::OpenCenter) && probe.press(Study::Family) &&
          study.page==FamilyLink && probe.panel();
  strcpy(study.linkSSID,"WordIsle-DEMO");strcpy(study.linkKey,"DEMOONLYABC234");
  strcpy(study.linkAddress,"http://192.0.2.1");strcpy(study.linkPin,"00123456");
  study.linkMinutes=10;study.linkNote=Study::LinkOn;
  for(unsigned dark=0;ok && dark<2;dark++){
    probe.night=dark;study.dark=bool(dark);
    displayFrame();
    ok=probe.panel() && probe.has(Study::FamilyStop) && probe.capture(dark?"qr-night":"qr-day");
  }
  study.linkNote=Study::LinkOff;
  study.dark=false;probe.night=0;
  study.daily.calendar(study.today);
  study.daily.minutes=5;study.daily.seconds=299;
  study.page=GamePlay;
  bool rest=!study.daily.advance(999) && !study.enforceRest() &&
            study.daily.advance(1)==1 && study.enforceRest() && study.page==Rest;
  if(rest){
    auto hasArt=[](){
      int edges=0;
      for(int y=131;y<=231;y+=5)for(int x=590;x<690;x+=5)
        edges+=M5.Display.readPixel(x,y)!=M5.Display.readPixel(x+5,y);
      return edges>30;
    };
    displayFrame();
    rest=probe.panel() && hasArt() && probe.capture("rest") && probe.press(Study::Family) &&
         study.page==FamilyLink && probe.press(Back) && study.page==Rest;
    study.daily.calendar(0);study.dark=true;probe.night=1;displayFrame();
    rest=rest && probe.panel() && hasArt() && probe.capture("clock-rest");
    study.daily.calendar(study.today);
    study.daily.minutes=10;
    rest=rest && study.enforceRest() && study.page==Home;
  }
  study.stats.words[0].errors=1;study.stats.words[0].retry=1;
  unsigned goals[4];
  char buf[1024];
  bool api=FamilyData::goals("10,5,20,5",goals) && goals[1]==5 &&
      FamilyData{buf,sizeof buf}.report(study,30000,300,10,true) &&
      FamilyData{buf,sizeof buf}.mistakes(study,0) && !strncmp(buf,"[1,0,[[0,",9);
  study=*saved;delete saved;trial=false;
  syncBrightness();routeAudio(true);displayFrame();
  Serial.printf("WI2 PARENT pass=%d qr=%d rest=%d api=%d pixels=%d missed=%d\n",
    ok&&rest&&api&&!probe.mismatch,ok,rest,api,probe.samples,probe.mismatch);
}
