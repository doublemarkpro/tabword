// On-device tests use the actual button hit zones. No speech capture, user
// changes or radio unless the explicit diagnostic command requests a probe.
bool voiceProbe();
bool familyProbe();
void test3(){
  using namespace isle;
  auto old=new(std::nothrow) Study(study);
  if(!old){Serial.println("WI2 ERROR MEMORY");return;}
  bool safe=history3.flush(true);
  if(safe)safe=history3.read(study.profile,history3.seq&1?'a':'b');
  trial=true;
  auto press=[](int a){return invokeButton(a);};
  M5.Speaker.stop(0);study.page=Home;study.p.volume=0;study.phonesVolume=0;study.sound=Quiet;
  displayFrame();
  bool plan=press(Study::OpenCenter)&&press(Study::DailyGoal)&&press(Study::GoalDown)&&press(Back)
      &&press(Study::Overview)&&press(Study::Calendar)&&press(Study::Grades)&&press(Back)
      &&press(Study::Accounts)&&press(Study::MakeCopy)&&press(Study::ResetConfirmation)&&press(Back);
  int index=active.starts[study.p.unit];
  bool lex=press(Study::OpenWords)&&press(Study::DHide)&&press(Study::DSave+index)&&press(Back);
  study.p.volume=20;study.phonesVolume=10;
  bool paper=press(Study::DrillCustom)&&press(Study::DAll)&&press(Study::DPaper)
    &&press(Study::DClock)&&press(Study::DBegin)&&study.dWritten()&&press(Reveal)&&press(Check)&&press(Back)&&press(Back);
  bool exam=press(Study::Tests)&&press(Study::DAll)&&press(Study::DSize)&&press(Study::DBegin);
  for(int k=0;k<5&&exam;k++)exam=press(DontKnow);
  exam=exam&&study.page==DrillResult&&study.dCorrect==0&&press(Study::DRetry)&&press(Back)&&press(Back);
  bool errors=press(Study::Mistakes)&&press(Study::SmartPractice)&&press(Back)&&press(Back);
  bool game=press(Study::MyIsland)&&press(Back)&&press(Study::Challenges);
  int games=0;
  for(int k=0;k<5&&game;k++){
    game=press(Study::GChoose+k)&&study.page==GamePlay&&study.game.count>0;
    if(k==0)game=game&&press(Study::GHide);
    if(game)game=press(Study::GPick)&&press(Back);
    games+=game;
  }
  game=game&&press(Back)&&press(Study::Family)&&press(Back)&&press(Back);
  const auto *part=esp_ota_get_running_partition();
  const auto *alt=esp_ota_get_next_update_partition(nullptr);
  bool ota=part&&alt&&part->address!=alt->address&&alt->size==0x7e0000;
  M5.Speaker.stop(0);study=*old;delete old;trial=false;syncBrightness();routeAudio(true);displayFrame();
  Serial.printf("WI2 V3 pass=%d backup=%d plan=%d lex=%d paper=%d exam=%d errors=%d games=%d hub=%d ota=%d profile=%d seq=%u\n",
    safe&&plan&&lex&&paper&&exam&&errors&&game&&ota,safe,plan,lex,paper,exam,errors,games,game,ota,study.profile+1,unsigned(history3.seq));
}
void verifyInstalled3(unsigned size,unsigned n){
  auto slot=esp_ota_get_running_partition();
  uint8_t sig[80],hash[32];
  if(!slot||size<1000||size>slot->size||n>sizeof sig||n<64||!getPayload(sig,n)){Serial.println("WI2 ERROR SIG");return;}
  uint8_t *scratch=isle::Storage::allocate(32768);
  if(!scratch){Serial.println("WI2 ERROR ALLOC");return;}
  mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
  bool ok=mbedtls_sha256_starts(&ctx,0)==0;
  for(size_t i=0;ok&&i<size;i+=32768){
    size_t count=size-i<32768?size-i:32768;
    ok=esp_partition_read(slot,i,scratch,count)==ESP_OK && mbedtls_sha256_update(&ctx,scratch,count)==0;
    delay(1);
  }
  free(scratch);
  ok=ok&&mbedtls_sha256_update(&ctx,(const uint8_t*)&ReleaseID,4)==0&&mbedtls_sha256_finish(&ctx,hash)==0;
  mbedtls_sha256_free(&ctx);
  ok=ok&&verifySignature(hash,sig,n);
  hash[0]^=1;ok=ok&&!verifySignature(hash,sig,n);
  Serial.printf("WI2 SIGN pass=%d build=%u\n",ok,unsigned(ReleaseID));
}
