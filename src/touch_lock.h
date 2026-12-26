#pragma once
#include <stdint.h>

namespace isle {
// A touch guard, kept out of the saved pupil/settings records. After lock,
// cancellation or release, require all fingers up before accepting a new press.
struct TouchLock {
  static constexpr uint32_t HoldMs=1500,IdleMs=10000;
  static constexpr int X=426,Y=457,W=428,H=98;
  enum Phase { WaitUp, Ready, Holding };
  Phase phase=WaitUp;
  int finger=-1,percent=0;
  uint32_t started=0,lastTouch=0;
  bool backlightOff=true;

  // Physical panel only. The browser preview has no backlight. The original
  // locking finger, the wake gesture and the unlock hold must be separate.
  bool panelInput(uint32_t now,int count,bool fresh){
    if(backlightOff){
      if(!count)phase=Ready;
      else if(phase==Ready){
        phase=WaitUp;
        if(fresh){backlightOff=false;lastTouch=now;}
      }
      return false;
    }
    // Start the idle interval at release, including a cancelled hold.
    if(count || phase!=Ready)lastTouch=now;
    else if(now-lastTouch>=IdleMs){backlightOff=true;return false;}
    return true;
  }
  bool update(uint32_t now,int count,int id,bool fresh,bool inside) {
    if(!count){phase=Ready;percent=0;return false;}
    if(phase==WaitUp)return false;
    if(count!=1 || !inside || (phase==Holding&&(id!=finger || fresh))){
      phase=WaitUp;percent=0;return false;
    }
    if(phase==Ready){
      if(!fresh){phase=WaitUp;return false;}
      finger=id;started=now;phase=Holding;
    }
    uint32_t ms=now-started;
    if(ms>=HoldMs){phase=WaitUp;percent=0;return true;}
    percent=int(ms*100/HoldMs);return false;
  }
};
}
