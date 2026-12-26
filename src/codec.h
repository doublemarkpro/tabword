#pragma once
#include <stdint.h>
#include <stddef.h>

// Headerless, high nibble first. Each utterance starts at predictor/index 0.
inline void decodeVoice(const uint8_t *in, size_t bytes, int16_t *out) {
  static constexpr int16_t steps[] = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
    73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,
    449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
    2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,
    7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,
    24623,27086,29794,32767
  };
  static constexpr int8_t adjust[]={-1,-1,-1,-1,2,4,6,8};
  int pos=0,level=0;
  for(size_t i=0;i<bytes;++i) {
    int v=in[i];
    for(int b=4;b>=0;b-=4) {
      const int n=(v>>b)&15, step=steps[pos];
      int diff=step>>3;
      if(n&4) diff+=step;
      if(n&2) diff+=step>>1;
      if(n&1) diff+=step>>2;
      level+=(n&8)?-diff:diff;
      if(level< -32768) level=-32768;
      if(level>32767) level=32767;
      *out++=int16_t(level);
      pos+=adjust[n&7];
      if(pos<0) pos=0;
      if(pos>88) pos=88;
    }
  }
}
