#pragma once
#include <stdint.h>

namespace isle {
// This counter belongs to a pupil, independent of the active book and its
// rotating SD checkpoints. One versioned NVS value commits the whole state.
struct DailyLimit {
  uint32_t seconds=0,partial=0;
  uint16_t day=0;
  uint8_t minutes=0;
  bool clockOK=false;
  static bool valid(unsigned m){return m<=120 && m%5==0;}
  uint64_t pack()const{
    return (uint64_t(0x31)<<56)|(uint64_t(minutes)<<48)|(uint64_t(day)<<32)|seconds;
  }
  bool unpack(uint64_t v){
    if((v>>56)!=0x31 || !valid(uint8_t(v>>48)) || uint32_t(v)>86400)return false;
    minutes=uint8_t(v>>48);day=uint16_t(v>>32);seconds=uint32_t(v);
    partial=0;clockOK=false;
    return true;
  }
  void calendar(uint16_t date,bool manual=false){
    clockOK=date && (manual || date>=day);
    if(!clockOK)return;
    // The first calibration and a manual correction backwards preserve use.
    if(day && date>day)seconds=partial=0;
    day=date;
  }
  bool blocked()const{
    return minutes && (!clockOK || seconds>=unsigned(minutes)*60);
  }
  unsigned advance(uint32_t ms){
    if(blocked())return 0;
    const uint32_t cap=minutes?unsigned(minutes)*60:86400;
    if(seconds>=cap)return 0;
    uint64_t total=uint64_t(partial)+ms;
    unsigned n=unsigned(total/1000);
    if(n>cap-seconds)n=cap-seconds;
    seconds+=n;
    partial=seconds==cap?0:total%1000;
    return n;
  }
};
}
