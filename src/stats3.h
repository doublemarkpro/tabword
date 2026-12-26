#pragma once
namespace isle {
struct Word3 {
  uint16_t errors=0,meaning=0,spelling=0;
  uint8_t readLevel=0,spellLevel=0,clean=0,retry=0;
  char last[32]={};
};
struct Day3 {uint16_t date=0,fresh=0,drill=0,review=0,ok=0,answers=0,fixed=0; uint32_t seconds=0;};
struct Stats3 {
  uint32_t stars=0,total=0,correct=0,spell=0,spellOK=0,seconds=0;
  uint16_t streak=0,days=0,lastDay=0,date=0,learned=0,dictated=0,reviewed=0,fixed=0;
  uint16_t target=10,dictGoal=10,reviewGoal=10,fixGoal=5;
  uint8_t bestExam=0,nExams=0,scores[10]={};
  uint16_t examDays[10]={};
  Day3 calendar[35]={};
  Word3 words[Count]={};
};
}
