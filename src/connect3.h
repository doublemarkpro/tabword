// Included in the firmware namespace. No STA, saved credentials or cloud.
// All resources travel over a one-client, ten-minute, device-initiated AP.
#include "family_web.h"
#include "parent_data.h"

// On the P4, repeatedly tearing down the C6 hosted/SDIO driver loses AP
// events and RAM. Retain the network interface, stop the radio between uses,
// and configure a fresh password before each subsequent start.
static esp_netif_t *apDriver=nullptr;
static wifi_mode_t apMode(){
  wifi_mode_t mode=WIFI_MODE_NULL;
  if(apDriver)esp_wifi_get_mode(&mode);
  return mode;
}
static IPAddress radioIP(){
  esp_netif_ip_info_t info={};
  if(apDriver && esp_netif_is_netif_up(apDriver))esp_netif_get_ip_info(apDriver,&info);
  return IPAddress(info.ip.addr);
}
static bool hasSSID(const char *ssid){
  wifi_config_t cfg={};
  return apDriver && esp_wifi_get_config(WIFI_IF_AP,&cfg)==ESP_OK &&
    strlen(ssid)<sizeof cfg.ap.ssid && !memcmp(cfg.ap.ssid,ssid,strlen(ssid)+1);
}
static bool radioStart(const char* ssid,const char* key,bool hidden){
  if(!apDriver){
    WiFi.setPins(12,13,11,10,9,8,15);
    if(!::wifiLowLevelInit(false))return false;
    apDriver=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if(!apDriver)return false;
  }
  wifi_config_t cfg={};
  auto &ap=cfg.ap;
  ap.ssid_len=strlen(ssid);memcpy(ap.ssid,ssid,ap.ssid_len);
  memcpy(ap.password,key,strlen(key));
  ap.channel=6;ap.max_connection=1;ap.beacon_interval=100;
  ap.ssid_hidden=hidden;ap.authmode=WIFI_AUTH_WPA2_PSK;ap.pairwise_cipher=WIFI_CIPHER_TYPE_CCMP;
  bool ok=esp_wifi_set_mode(WIFI_MODE_AP)==ESP_OK && esp_wifi_set_config(WIFI_IF_AP,&cfg)==ESP_OK
          && esp_wifi_start()==ESP_OK;
  for(volatile uint8_t *p=ap.password;p<ap.password+sizeof ap.password;++p)*p=0;
  return ok;
}
static bool radioStop(){
  if(!apDriver)return true;
  esp_err_t stopped=esp_wifi_stop();
  uint32_t start=millis();
  while(esp_netif_is_netif_up(apDriver) && millis()-start<1800)delay(20);
  bool off=esp_wifi_set_mode(WIFI_MODE_NULL)==ESP_OK;
  return off && (stopped==ESP_OK||stopped==ESP_ERR_WIFI_NOT_STARTED) && !esp_netif_is_netif_up(apDriver);
}
static bool waitForAccessPoint(const char *ssid){
  // P4 delegates Wi-Fi to its C6 over SDIO. The AP_START event and netif
  // may arrive after the host RPC that sets the configuration has returned.
  uint32_t at=millis();
  while(millis()-at<2500){
    if(apMode()==WIFI_AP && hasSSID(ssid) && radioIP()!=IPAddress(0,0,0,0))return true;
    delay(35);
  }
  return false;
}
struct FamilyServer {
  using S=isle::Study;
  WebServer web{80};
  static constexpr uint32_t Lifetime=600000;
  uint32_t since=0,touched=0;
  unsigned failures=0;
  bool running=false,registered=false,finished=false,otaReady=false;
  int slot=-1,chunkCode=0;
  uint8_t *bytes=nullptr;
  size_t filled=0,length=0,beginAt=0,endAt=0;
  const char *chunkError=nullptr;
  bool current()const{
    return running && !trial && study.page==isle::FamilyLink &&
      failures<5 && millis()-since<Lifetime;
  }
  bool host(){
    String h=web.hostHeader();
    const char *ip=study.linkAddress+7;
    const String origin=web.header("Origin");
    return (h==ip || h==String(ip)+":80") &&
           (origin.isEmpty() || origin==study.linkAddress);
  }
  bool allowed(){
    if(!current() || !host())return false;
    String code=web.header("X-Pair");
    if(code.length()!=8 || code!=study.linkPin){++failures;return false;}
    return true;
  }
  void send(int code,const char *text,const char *type="text/plain; charset=utf-8"){
    web.sendHeader("Cache-Control","no-store");
    web.sendHeader("X-Content-Type-Options","nosniff");
    web.sendHeader("X-Frame-Options","DENY");
    web.send_P(code,type,text);
  }
  void deny(){send(403,"配对失败，请核对设备上的配对码。");}
  void report(){
    if(!allowed()){deny();return;}
    char buf[900];
    uint32_t elapsed=millis()-since;
    if(!FamilyData{buf,sizeof buf}.report(study,elapsed<Lifetime?Lifetime-elapsed:0,
         familyUsedSeconds(),familyLimitMinutes(),familyClockReady())){
      send(500,"报告生成失败。");return;
    }
    send(200,buf,"application/json");
  }
  void mistakes(){
    if(!allowed()){deny();return;}
    int offset=decimal(web.header("X-Offset"));
    if(offset<0||offset>study.errorCount()||offset%FamilyData::PageSize){
      send(400,"请刷新报告后重试。");return;
    }
    // Five cards, including JSON escaping of names, translations and input.
    auto buf=(char*)isle::Storage::allocate(10240);
    if(!buf){send(503,"可用内存不足。");return;}
    if(FamilyData{buf,10240}.mistakes(study,offset))send(200,buf,"application/json");
    else send(500,"错词读取失败。");
    free(buf);
  }
  void goals(){
    if(!allowed()){deny();return;}
    unsigned values[4];
    if(!FamilyData::goals(web.header("X-Goals").c_str(),values,isle::active.count)){
      send(400,"请检查四项学习目标。");return;
    }
    if(!FamilyData::saveGoals(study,history3,values)){
      send(503,"目标保存失败，请检查存储卡。");return;
    }
    send(200,"已保存本册每日任务。");
  }
  void limit(){
    if(!allowed()){deny();return;}
    int minutes=decimal(web.header("X-Minutes"));
    if(minutes<0||minutes>120||minutes%5){send(400,"请选择有效的时长。");return;}
    if(minutes&&!familyClockReady()){send(409,"请先同步手机时间。");return;}
    if(!familySetLimit(unsigned(minutes))){send(503,"时间设置未能保存。");return;}
    send(200,minutes?"已保存本学员的每日限时。":"已取消本学员的每日限时。");
  }
  void clockSync(){
    if(!allowed()){deny();return;}
    int y,m,d,h,n,s;char extra;
    String val=web.header("X-Local");
    if(sscanf(val.c_str(),"%4d,%2d,%2d,%2d,%2d,%2d%c",&y,&m,&d,&h,&n,&s,&extra)!=6 ||
       y<2024 || y>2099 || m<1 || m>12 || d<1 || d>31 || h<0 || h>23 ||
       n<0 || n>59 || s<0 || s>59){send(400,"手机时间无效。");return;}
    const int month[]={31,28+(y%4==0),31,30,31,30,31,31,30,31,30,31};
    if(d>month[m-1]){send(400,"日期无效。");return;}
    if(!M5.Rtc.isEnabled()){send(503,"设备时钟不可用。");return;}
    tm t{};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;
    t.tm_hour=h;t.tm_min=n;t.tm_sec=s;
    int days=(y-2000)*365+(y-1997)/4+d-1;
    for(int i=0;i<m-1;i++)days+=month[i];
    t.tm_wday=(6+days)%7;
    M5.Rtc.setDateTime(&t);
    auto check=M5.Rtc.getDateTime();
    if(check.date.year!=y || check.date.month!=m || check.date.date!=d ||
       check.time.hours!=h || check.time.minutes!=n){send(500,"时钟回读失败。");return;}
    refreshDay();study.rollDay();familyClockChanged();history3.queue();
    send(200,"设备已同步手机时间。");
  }
  void clear(){
    free(bytes);bytes=nullptr;
    slot=-1;filled=length=beginAt=endAt=0;finished=false;
  }
  void reject(int code,const char *why){
    clear();chunkCode=code;chunkError=why;
  }
  static int decimal(const String &s){
    if(s.isEmpty() || s.length()>8)return -1;
    int v=0;for(unsigned i=0;i<s.length();++i){
      if(s[i]<'0'||s[i]>'9')return -1;
      v=10*v+s[i]-'0';
    }
    return v;
  }
  // Each PUT carries at most 256 KiB. Keep one strictly ordered transfer in
  // PSRAM, independent of any files on the card, until verification succeeds.
  void startChunk(){
    finished=false;chunkCode=0;chunkError=nullptr;
    int count=web.clientContentLength();
    if(count<0 || count>262144){
      // Abort an oversized raw body immediately instead of draining it.
      reject(413,"数据片过大。");web.client().stop();return;
    }
    if(!allowed()){reject(403,"请重新配对。");return;}
    const String target=web.header("X-Slot");
    int id=target=="ota"?isle::TotalBooks:decimal(target);
    int len=decimal(web.header("X-Size")),at=decimal(web.header("X-At"));
    if(web.header("Content-Type")!="application/octet-stream" || id<0 || id>isle::TotalBooks ||
       (id==isle::TotalBooks && target!="ota") || (id!=isle::TotalBooks && target.length()!=1) ||
       len<(id==isle::TotalBooks?4096:int(sizeof(isle::PackHeader))) ||
       len>(id==isle::TotalBooks?0x7e0000+80:int(isle::PackLimit)) || at<0 ||
       at>=len || count<=0 || count>len-at){
      reject(400,"文件或数据片长度不符。");return;
    }
    if(id==isle::TotalBooks && otaReady){reject(409,"已安装固件，请先重启。");return;}
    if(at==0){
      clear();
      if(id!=isle::TotalBooks){
        if(!isle::library.mounted){reject(503,"请检查存储卡。");return;}
        uint64_t total=SD.totalBytes(),used=SD.usedBytes();
        if(total<used || total-used<uint64_t(len)+65536){
          reject(507,"存储卡空间不足。");return;
        }
      }
      bytes=isle::Storage::allocate(len);
      if(!bytes){reject(507,"内存不足，请重启设备后重试。");return;}
      slot=id;length=len;
    }
    if(!bytes || slot!=id || length!=size_t(len) || filled!=size_t(at)){
      reject(409,"传输中断，请重新上传。");return;
    }
    beginAt=filled;endAt=filled+count;touched=millis();
  }
  void chunk(){
    auto &raw=web.raw();
    if(raw.status==RAW_START){startChunk();return;}
    if(raw.status==RAW_ABORTED){reject(400,"传输中断。");return;}
    if(chunkCode)return;
    if(!current() || !bytes || filled<beginAt || filled>endAt || endAt>length){
      reject(403,"本次连接已结束。");return;
    }
    if(raw.status==RAW_WRITE){
      if(!raw.currentSize || raw.currentSize>sizeof(raw.buf) ||
         raw.currentSize>endAt-filled || raw.totalSize!=filled-beginAt+raw.currentSize){
        reject(400,"数据长度不符。");return;
      }
      memcpy(bytes+filled,raw.buf,raw.currentSize);
      filled+=raw.currentSize;touched=millis();
    }else if(raw.status==RAW_END && raw.totalSize==endAt-beginAt)finished=true;
  }
  void commit(){
    if(chunkCode){send(chunkCode,chunkError);return;}
    if(!bytes || !finished || filled!=endAt || !current() || !allowed()){
      clear();send(400,"传输未完成。");return;
    }
    finished=false;
    if(filled<length){send(200,"OK");return;}
    if(slot==isle::TotalBooks){
      bool ok=installOTA(bytes,length);
      clear();otaReady|=ok;
      send(ok?200:422,ok?"固件已安装，请手动重启设备。":"签名校验或固件写入失败。");
      return;
    }
    uint8_t hash[32];
    if(slot<0 || slot>=isle::TotalBooks || mbedtls_sha256(bytes,length,hash,0)!=0 ||
       memcmp(hash,isle::BookHashes[slot],sizeof hash)!=0){
      clear();send(422,"教材版本或册别不符，未写入。");return;
    }
    bool ok=store.install(slot,bytes,length)==nullptr;
    clear();
    send(ok?200:500,ok?"教材已安装，请手动重启设备。":"教材写入失败，请检查存储卡。");
  }
  void setupRoutes(){
    if(registered)return;
    registered=true;
    const char *headers[]={"X-Pair","X-Size","X-At","X-Slot","X-Local","X-Goals","X-Offset","X-Minutes","Origin","Content-Type"};
    web.collectHeaders(headers,sizeof(headers)/sizeof(*headers));
    web.on("/",HTTP_GET,[this]{
      if(!current() || !host()){deny();return;}
      web.sendHeader("Content-Security-Policy","default-src 'none'; connect-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'");
      send(200,FamilyHTML,"text/html; charset=utf-8");
    });
    web.on("/report",HTTP_POST,[this]{report();});
    web.on("/goals",HTTP_POST,[this]{goals();});
    web.on("/limit",HTTP_POST,[this]{limit();});
    web.on("/mistakes",HTTP_POST,[this]{mistakes();});
    web.on("/clock",HTTP_POST,[this]{clockSync();});
    web.on("/update",HTTP_PUT,[this]{commit();},[this]{chunk();});
    web.onNotFound([this]{send(404,"Not found");});
  }
  void close(S::LinkNote reason){
    clear();
    if(running){
      web.client().stop();web.stop();
      if(!radioStop())reason=S::LinkError;
    }
    running=false;study.linkNote=reason;study.linkMinutes=0;
    memset(study.linkKey,0,sizeof study.linkKey);
    memset(study.linkPin,0,sizeof study.linkPin);
  }
  void open(){
    if(running||trial){if(!running)study.linkNote=S::LinkError;return;}
    const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    snprintf(study.linkSSID,sizeof study.linkSSID,"WordIsle-%04X",unsigned(esp_random()&0xffff));
    for(int i=0;i<14;++i)study.linkKey[i]=alphabet[esp_random()&31];
    study.linkKey[14]=0;
    snprintf(study.linkPin,sizeof study.linkPin,"%08u",unsigned(esp_random()%100000000));
    running=true;
    if(!radioStart(study.linkSSID,study.linkKey,false) ||
       !waitForAccessPoint(study.linkSSID)){
      close(S::LinkError);return;
    }
    snprintf(study.linkAddress,sizeof study.linkAddress,"http://%s",radioIP().toString().c_str());
    failures=0;since=millis();
    setupRoutes();web.begin();
    study.linkMinutes=10;study.linkNote=S::LinkOn;
  }
  void tick(){
    if(study.page!=isle::FamilyLink){
      if(running)close(S::LinkEnded);
      return;
    }
    int action=study.voiceRequest;study.voiceRequest=0;
    if(action==S::FamilyStop){
      close(S::LinkEnded);displayFrame();return;
    }
    if(action==S::FamilyStart && !running){
      study.linkNote=S::LinkOpening;displayFrame();
      open();displayFrame();return;
    }
    if(!running)return;
    if(current())web.handleClient();
    if(!current()){
      close(failures>=5?S::LinkLocked:S::LinkEnded);displayFrame();return;
    }
    if(bytes && millis()-touched>30000)clear();
    int minutes=10-(millis()-since)/60000;
    if(minutes!=study.linkMinutes){study.linkMinutes=minutes;displayFrame();}
  }
} familyServer;
#include "verify_parent.h"
void familyLoop(){familyServer.tick();}

// Explicit self-test only. The ephemeral radio is never the family service.
// The HTTP handler accepts only the device's own AP address and never exposes user or device data.
bool familyProbe(){
  if(!trial || familyServer.running || study.voiceRecording || apMode()!=WIFI_OFF)return false;
  char ssid[28],key[25];
  snprintf(ssid,sizeof ssid,"WI-Test-%08X",unsigned(esp_random()));
  for(int i=0;i<24;++i)key[i]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[esp_random()&31];
  key[24]=0;
  bool ap=radioStart(ssid,key,true);
  for(volatile char *p=key;p<key+sizeof key;++p)*p=0;
  bool ok=false;
  bool configured=ap&&waitForAccessPoint(ssid);
  Serial.printf("Radio up=%d configured=%d mode=%d ssid=%d ip=%d\n",ap,configured,int(apMode()),hasSSID(ssid),radioIP()!=IPAddress(0,0,0,0));
  if(configured){
    const IPAddress local=radioIP();
    const uint16_t port=18081;
    IPAddress loop(127,0,0,1);
    struct ProbeServer:WebServer {using WebServer::WebServer; bool listening(){return bool(_server);}};
    ProbeServer test(port);
    test.on("/check",HTTP_GET,[&]{
      if(test.client().remoteIP()==local || test.client().remoteIP()==loop)test.send(200,"text/plain","WI-OK");
      else test.send(403,"text/plain","Denied");
    });
    test.begin();Serial.printf("Radio listening=%d\n",test.listening());
    WiFiClient client;
    delay(160);
    int connected=client.connect(local,port,1600);
    Serial.printf("Radio self-connection=%d errno=%d netif=%d\n",connected,errno,esp_netif_is_netif_up(apDriver));
    if(!connected){
      client.stop();connected=client.connect(loop,port,1600);
      Serial.printf("Radio loopback=%d errno=%d\n",connected,errno);
    }
    if(connected){
      client.printf("GET /check HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",local.toString().c_str());
      uint32_t start=millis();
      char buf[448]={};size_t n=0;
      while(millis()-start<1200 && n<sizeof buf-1){
        test.handleClient();
        while(client.available() && n<sizeof buf-1){
          int c=client.read();if(c<0)break;
          buf[n++]=char(c);
        }
        if(strstr(buf," 200 ") && strstr(buf,"\r\n\r\nWI-OK")){ok=true;break;}
        delay(2);
      }
      Serial.printf("Radio httpBytes=%u status200=%d body=%d\n",unsigned(n),strstr(buf," 200 ")!=nullptr,strstr(buf,"WI-OK")!=nullptr);
    }
    client.stop();test.client().stop();test.stop();
  }
  bool closed=radioStop();
  Serial.printf("Radio off=%d mode=%d http=%d\n",closed,int(apMode()),ok);
  return closed && apMode()==WIFI_OFF && ok;
}
