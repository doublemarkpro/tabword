// Included in UI. Keep visible copy here so the font packer can find it.
void labWave(int y,const uint8_t *values,const char *name,int ms,RGB ink){
  label(name,90,y-15,27,Ink,Heavy);
  if(ms)snprintf(buf,sizeof buf,"%d.%02d s",ms/1000,(ms%1000)/10);
  else snprintf(buf,sizeof buf,"--");
  label(buf,90,y+19,21,Muted);
  for(int i=0;i<Study::WaveBars;i++){
    int h=2+int(values[i])*36/100;
    rect(250+i*18,y-h,9,2*h,values[i]?ink:Track,4);
  }
}
void voiceUI(){
  if(s.page==FamilyLink){
    heading("家长连接");
    label("仅本机热点  ·  不上传云端",1228,54,25,Muted,Body,1);
    if(s.linkNote==Study::LinkOn){
      frame(48,134,590,440,26,Paper);
      frame(665,134,566,440,26,Pale,Rule);
      label("1   手机连接此无线网络",84,186,31,Ink,Heavy);
      label("网络名称",86,251,25,Muted);
      label(s.linkSSID,86,300,35,Ink,Heavy,-1,514);
      label("本次密码",86,367,25,Muted);
      label(s.linkKey,86,417,38,Green,Heavy,-1,514);
      label("手机提示无法上网时，选择保持连接。",86,517,24,Muted,Body,-1,517);
      sticker(24,1164,186,42);
      label("2   用浏览器打开",704,186,31,Ink,Heavy);
      label(s.linkAddress,704,260,33,Green,Heavy,-1,488);
      label("输入本次配对码",704,352,25,Muted);
      label(s.linkPin,702,419,56,Ink,Heavy);
      label("请勿把密码或配对码发给他人。",704,517,24,Muted,Body,-1,490);
      snprintf(buf,sizeof buf,"约 %d 分钟后关闭，离开本页也会断开。",s.linkMinutes);
      label(buf,54,646,25,Muted,Body,-1,744);
      button(Study::FamilyStop,824,604,406,84,"断开连接",None,1,30);
    }else{
      bool opening=s.linkNote==Study::LinkOpening;
      frame(48,140,1184,385,28,Paper);
      sticker(14,1044,303,156);
      sticker(19,1112,363,68);
      label("用手机查看学习报告",90,223,42,Ink,Heavy);
      label("还可以校准时间，安装配套教材包或升级固件。",90,312,30,Ink,Body);
      label("只允许一部手机连接，热点将在 10 分钟后关闭。",90,373,27,Muted);
      label("跟读录音始终保留在设备内存，不会发送到手机。",90,427,27,Muted);
      const char *msg=opening?"正在启动热点，请稍候…":
        s.linkNote==Study::LinkError?"热点启动失败，请检查无线模块后重试。":
        s.linkNote==Study::LinkLocked?"配对失败次数过多，热点已关闭。":
        s.linkNote==Study::LinkEnded?"本次连接已结束。":"当前未开启热点。请由家长操作。";
      label(msg,55,614,26,Muted,Body,-1,720);
      button(opening?0:Study::FamilyStart,824,567,406,94,opening?"正在启动":"开启家长热点",PhoneIcon,opening?4:0,30);
    }
    return;
  }
  heading("跟读练习");
  sticker(16,321,53,52);
  const auto &c=active.rows[s.voiceIndex];
  bool rec=s.voiceRecording;
  button(rec?0:Study::VoiceWord,810,17,190,71,"单词",None,s.voiceSentence?2:0,27);
  button(rec?0:Study::VoiceSentence,1017,17,210,71,"例句",None,s.voiceSentence?0:2,27);
  label(s.voiceSentence?c.example:c.word,640,161,s.voiceSentence?43:51,Ink,Title,0,1150);
  label(s.voiceSentence?c.translation:c.zh,640,216,26,Muted,Body,0,1150);
  frame(48,259,1184,202,25,Paper);
  labWave(311,s.modelWave,"示范",s.modelMs,Accent);
  rect(88,360,1100,2,Rule);
  labWave(410,s.ownWave,"我的跟读",rec?s.recordedMs:s.ownMs,night?Sun:Coral);
  const char *tips[]={"先听示范，再点录音跟读。","正在录音，读完请点停止。","声音较轻，请靠近一点再试。",
    "读得稍快，试着放慢一点。","读得稍慢，再听听示范。","两次的节奏很接近！","再听一次，留意停顿和重音。",
    "暂时无法录音或播放，请重试。","音量已关闭，请先调高音量。"};
  label(tips[s.voiceNote],640,501,29,s.voiceNote==Study::VError?Coral:Green,Heavy,0,1140);
  if(rec){
    bar(75,588,712,s.recordedMs,s.recordLimitMs,15);
    button(Study::VoiceStop,835,551,354,91,"停止录音",StopIcon,1,31);
  }else{
    button(Study::VoiceModel,68,551,353,91,"听示范",Audio,2,30);
    button(Study::VoiceRecord,449,551,382,91,s.voiceHasTake?"重新录音":"开始录音",MicIcon,0,30);
    button(s.voiceHasTake?Study::VoiceMine:0,859,551,353,91,"听我的录音",Audio,s.voiceHasTake?2:4,28);
  }
  label("仅比较声音节奏，不判断发音对错。退出后清除录音。",640,684,22,Muted,Body,0,1160);
}
