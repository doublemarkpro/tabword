// Fixed, anonymous pupil only. Never capture the owner's progress or hotspot.
void testTune(){
  using namespace isle;
  if(trial || study.page!=Home || study.voiceRecording){Serial.println("WI2 ERROR BUSY");return;}
  flushOptions(true);
  if(options.pending || !history3.flush(true)){Serial.println("WI2 ERROR STATE");return;}
  auto *saved=new(std::nothrow) Study(study);
  auto *fresh=new(std::nothrow) Study();
  if(!saved || !fresh){delete saved;delete fresh;Serial.println("WI2 ERROR MEMORY");return;}
  M5.Speaker.stop(0);trial=true;study=*fresh;delete fresh;
  study.today=9500;study.rollDay();study.rng=19;study.p.volume=0;study.p.automatic=0;
  study.page=Home;study.dark=false;study.audio=true;
  int seen[TotalBooks];memcpy(seen,library.studied,sizeof seen);
  GameProbe t{0,0,1};
  // LEDC latches the next duty at the PWM period boundary. Synthetic
  // event timestamps advance the touch guard, not the physical timer.
  unsigned pwmBefore=0,pwmOff=0,pwmWake=0,pwmIdle=0,pwmNight=0;
  auto duty=[](){
    delay(2);
    return unsigned(ledcRead(22));
  };
  auto sampleBooks=[&](){
    for(int i=0;i<TotalBooks;++i)library.studied[i]=library.counts[i]*(i%4+1)/4;
    displayFrame();
  };
  auto run=[&]()->int{
#define EXPECT_UI(expr) do{if(!(expr))return __LINE__;}while(false)
    syncBrightness();displayFrame();
    pwmBefore=duty();EXPECT_UI(pwmBefore>0);
    EXPECT_UI(t.panel() && t.capture("home"));
    EXPECT_UI(t.press(LockScreen) && study.page==Locked && t.panel() && t.capture("lock"));
    EXPECT_UI(!t.has(StudyNow) && !t.has(Back) && t.has(UnlockScreen));
    pwmOff=duty();
    EXPECT_UI(study.guard.backlightOff && M5.Display.getBrightness()==0 && pwmOff==0);
    lockedInput(10,0,-1,false,false);
    lockedInput(20,1,1,true,true);
    lockedInput(1900,1,1,false,true);
    pwmWake=duty();
    EXPECT_UI(!study.guard.backlightOff && M5.Display.getBrightness()==study.p.light && pwmWake==pwmBefore && study.page==Locked && !study.guard.percent);
    lockedInput(2000,0,-1,false,false);
    lockedInput(12000,0,-1,false,false);
    pwmIdle=duty();
    EXPECT_UI(study.guard.backlightOff && M5.Display.getBrightness()==0 && pwmIdle==0);
    lockedInput(12010,1,1,true,true);
    lockedInput(12020,0,-1,false,false);
    lockedInput(12040,1,1,true,true);
    lockedInput(12055,1,1,false,true);
    ui.lockMeter();blit(466,572,348,22);
    EXPECT_UI(study.guard.percent==1 && t.panel() && t.capture("lock-start"));
    lockedInput(12920,1,1,false,true);
    EXPECT_UI(study.page==Locked && study.guard.percent==58);
    ui.lockMeter();blit(466,572,348,22);
    EXPECT_UI(t.panel() && t.capture("lock-part"));
    lockedInput(12940,0,-1,false,false);
    lockedInput(13320,1,2,true,true);
    lockedInput(14819,1,2,false,true);
    EXPECT_UI(study.page==Locked && lockedInput(14820,1,2,false,true) && study.page==Home);
    displayFrame();
    EXPECT_UI(t.press(Settings) && t.panel() && t.capture("settings"));
    EXPECT_UI(t.press(Orientation) && study.page==OrientationPage && t.press(Inverted));
    EXPECT_UI(!study.rotated && study.rotateNext && study.orientationNote==1 && t.panel() && t.capture("orientation"));
    EXPECT_UI(t.press(Upright) && !study.rotateNext && t.press(Back) && study.page==Options && t.press(Back));
    EXPECT_UI(t.press(BookList) && study.page==Books);
    sampleBooks();
    EXPECT_UI(t.panel() && t.capture("books"));
    checkMeter(64);
    EXPECT_UI(t.panel() && t.capture("check"));
    displayFrame();
    loadingBook=active.id;bookProgress(0);bookProgress(53);
    EXPECT_UI(t.panel() && t.capture("loading"));
    bookProgress(95);bookProgress(98);bookProgress(100);
    EXPECT_UI(t.panel() && t.press(Back));
    EXPECT_UI(t.press(StudyNow) && study.page==Quiz && t.panel() && t.capture("quiz"));
    EXPECT_UI(t.press(DontKnow) && study.page==Detail && t.panel() && t.capture("detail"));
    EXPECT_UI(t.press(TrackVoice) && study.page==VoiceLab && t.panel() && t.press(Back));
    EXPECT_UI(study.page==Detail && t.press(Advance) && study.page==Quiz && t.panel());
    EXPECT_UI(t.press(Back) && t.press(Practice) && study.page==Spell && t.panel());
    for(int j=0;j<2;j++){
      for(int i=0;i<study.need;i++)EXPECT_UI(t.press(Letter+study.expect[i]-'a'));
      EXPECT_UI(t.panel() && t.press(Check) && study.verdict==1 && t.panel());
      EXPECT_UI(t.press(Advance) && study.page==Spell && t.panel());
    }
    EXPECT_UI(t.capture("spelling"));
    EXPECT_UI(t.press(Back) && t.press(Settings));
    // Fill two lessons of this synthetic pupil. The board adapter suppresses
    // all SD/NVS writes in trial mode, including after confirmation.
    EXPECT_UI(trial && active.lessons>1);
    EXPECT_UI(active.lessons>=2 && active.lengths[1]>=2);
    int other=active.lessons-1;
    for(int j=0;j<smaller(12,active.lengths[0]);++j)study.p.rec[j].seen=true;
    int k=active.starts[other];
    study.p.rec[k].seen=study.p.rec[k].saved=true;
    study.stats.words[k].retry=1;
    study.p.setCursor(false,other,1);
    const auto stars=study.stats.stars;
    const auto known=study.seen(0);
    const auto savedCount=study.total();
    const auto seq=history3.seq;
    EXPECT_UI(t.press(Study::ManageProgress) && t.panel() && t.capture("progress"));
    EXPECT_UI(!t.has(ConfirmProfile) && t.press(Study::ClearUnit) && t.panel() && t.capture("confirm-unit"));
    EXPECT_UI(!t.has(Study::ClearBook) && t.press(Study::ResetConfirmation) && study.seen(0)==known);
    EXPECT_UI(t.press(Study::ClearUnit) && t.press(ConfirmProfile) && t.panel() && t.capture("cleared"));
    EXPECT_UI(study.undoOffered() && !study.seen(0) && !study.p.cursor(true,0) && study.seen(other)==1);
    EXPECT_UI(study.p.cursor(false,other)==1 && study.stats.words[k].retry && study.total()==savedCount);
    EXPECT_UI(t.press(ConfirmProfile) && study.notice==4 && study.seen(0)==known && t.panel());
    EXPECT_UI(t.press(Study::ResetConfirmation) && t.press(Back) && study.page==Options && t.press(FlipDark));
    t.night=1;
    EXPECT_UI(t.press(Study::ManageProgress) && t.press(Study::ClearBook) && t.panel() && t.capture("confirm-book"));
    EXPECT_UI(t.press(ConfirmProfile) && study.undoOffered() && !study.canClear(Study::ClearBook));
    EXPECT_UI(!study.errorCount() && study.total()==savedCount && study.stats.stars==stars && t.panel());
    EXPECT_UI(t.press(ConfirmProfile) && study.seen(0)==known && study.seen(other)==1 && study.stats.words[k].retry);
    EXPECT_UI(study.notice==4 && t.panel() && t.capture("restored") && t.press(Study::ResetConfirmation));
    EXPECT_UI(t.press(Back) && study.page==Options && history3.seq==seq && !resetStore.point);
    EXPECT_UI(t.panel() && t.capture("night") && t.press(LockScreen) && t.panel() && t.capture("lock-night"));
    pwmNight=duty();EXPECT_UI(M5.Display.getBrightness()==0 && pwmNight==0);
    return 0;
#undef EXPECT_UI
  };
  int line=run();
  memcpy(library.studied,seen,sizeof seen);
  M5.Speaker.stop(0);study=*saved;delete saved;trial=false;
  syncBrightness();routeAudio(true);displayFrame();
  Serial.printf("WI2 TUNE pass=%d line=%d taps=%d frames=%d pixels=%d missed=%d off_wake_hold=%d reset_undo=%d pwm=%u,%u,%u,%u,%u\n",
    !line&&!t.mismatch,line,t.taps,t.frames,t.samples,t.mismatch,!line,!line,pwmBefore,pwmOff,pwmWake,pwmIdle,pwmNight);
}
