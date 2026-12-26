// Included in Study. Temporary recordings and AP credentials never enter Progress.
enum VoiceCommand {
  VoiceWord=3000, VoiceSentence, VoiceModel, VoiceRecord, VoiceMine, VoiceStop,
  VoiceDismiss, FamilyStart=3050, FamilyStop
};
enum VoiceNote { VGuide, VBusy, VSoft, VShort, VLong, VClose, VRepeat, VError, VMuted };
enum LinkNote { LinkOff, LinkOpening, LinkOn, LinkError, LinkEnded, LinkLocked };
static constexpr int WaveBars=52;
int voiceIndex=0, voiceRequest=0;
Page voicePrevious=Home;
bool voiceSentence=false, voiceRecording=false, voiceHasTake=false;
VoiceNote voiceNote=VGuide;
uint8_t modelWave[WaveBars]={}, ownWave[WaveBars]={};
int modelMs=0, ownMs=0, recordedMs=0, recordLimitMs=0;
LinkNote linkNote=LinkOff;
char linkSSID[24]={}, linkKey[18]={}, linkPin[10]={}, linkAddress[24]={};
int linkMinutes=0;
void beginVoice(int index){
  if(index<0 || index>=active.count)return;
  voicePrevious=page;
  page=VoiceLab;voiceIndex=index;sound=Stop;
  voiceSentence=voiceHasTake=voiceRecording=false;
  voiceNote=VGuide;voiceRequest=VoiceWord;
  modelMs=ownMs=recordedMs=0;
  memset(modelWave,0,sizeof modelWave);memset(ownWave,0,sizeof ownWave);
}
void beginFamily(){
  voicePrevious=page;
  page=FamilyLink;sound=Stop;linkNote=LinkOff;voiceRequest=0;
}
void voiceTap(int action){
  sound=Quiet;
  if(action==Back){
    voiceRequest=0;page=voicePrevious;sound=Stop;
    return;
  }
  if(page==FamilyLink){
    if(action==FamilyStart || action==FamilyStop)voiceRequest=action;
  }else if(page==VoiceLab && action>=VoiceWord && action<=VoiceDismiss){
    if(!voiceRecording || action==VoiceStop)voiceRequest=action;
  }
}
