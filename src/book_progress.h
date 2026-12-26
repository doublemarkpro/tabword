#pragma once
#include <stddef.h>
#include <stdint.h>

namespace isle {
// One short-lived observer per load. Restoring the learner's checkpoint
// happens after Storage::load, so only the caller can report 100%.
class BookProgress {
  void (*report)(int);
  uint32_t lastAt=0;
  int last=0;
  void send(int value){
    last=value;
    if(report)report(value);
  }
public:
  explicit BookProgress(void (*callback)(int)=nullptr):report(callback){send(0);}

  // Count only complete reads. Suppress tiny or frequent repaints, but still
  // give a fast card intermediate updates without sleeping in the I/O path.
  void bytesRead(size_t done,size_t total,uint32_t now){
    if(!report || !total || !done || done>total || last>=94)return;
    int value=int(94ull*done/total);
    if(!value)value=1;
    if(value<=last)return;
    if(last && value<94 && value-last<16 &&
       (value-last<2 || uint32_t(now-lastAt)<70u))return;
    lastAt=now;
    send(value);
  }
  void checking(){if(last==94)send(95);}
  void validated(){if(last==95)send(98);}
};
}
