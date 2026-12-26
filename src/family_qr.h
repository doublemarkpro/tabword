#pragma once
#include "paint.h"

#if defined(ARDUINO) || defined(ISLE_QR_TEST)
#include <lgfx/utility/lgfx_qrcode.h>
#endif

namespace isle {
// Fixed version 4-M: up to 62 bytes. The generated SSID and passphrase
// use only letters, digits and a hyphen, so no WIFI field needs escaping.
inline bool drawFamilyQR(Paint &screen,const Study &s,bool web,int x,int y){
#if defined(ARDUINO) || defined(ISLE_QR_TEST)
  constexpr int version=4,side=33,scale=6,border=4;
  if(s.page!=FamilyLink || s.linkNote!=Study::LinkOn)return false;
  char payload[63]={};
  if(web){
    // Encode only the live AP address. Never append the pairing code.
    if(strstr(s.linkAddress,"http://")!=s.linkAddress || !s.linkAddress[7])return false;
    for(auto p=s.linkAddress+7;*p;++p)
      if(*p!='.' && (*p<'0' || *p>'9'))return false;
  }else{
    if(!*s.linkSSID || !*s.linkKey)return false;
    auto safe=[](const char *v){
      for(;*v;++v)if(!letter(*v) && (*v<'0'||*v>'9') && *v!='-')return false;
      return true;
    };
    if(!safe(s.linkSSID) || !safe(s.linkKey))return false;
  }
  int n=web?snprintf(payload,sizeof payload,"%s",s.linkAddress):
            snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",s.linkSSID,s.linkKey);
  QRCode qr{};
  uint8_t modules[(side*side+7)/8]={};
  bool ok=n>0 && n<int(sizeof payload) && lgfx_qrcode_getBufferSize(version)<=sizeof modules &&
          lgfx_qrcode_initText(&qr,modules,version,ECC_MEDIUM,payload)==0 && qr.size==side;
  if(ok){
    // Keep a four-module white quiet zone even when night mode is active.
    constexpr int edge=(side+2*border)*scale;
    screen.rect(x,y,edge,edge,0xffffff);
    for(int row=0;row<side;row++)for(int col=0;col<side;col++)
      if(lgfx_qrcode_getModule(&qr,col,row))
        screen.rect(x+(col+border)*scale,y+(row+border)*scale,scale,scale,0x000000);
  }
  for(volatile char *p=payload;p<payload+sizeof payload;++p)*p=0;
  for(volatile uint8_t *p=modules;p<modules+sizeof modules;++p)*p=0;
  return ok;
#else
  // The offline browser has no radio and never starts the pairing service.
  (void)screen;(void)s;(void)web;(void)x;(void)y;
  return false;
#endif
}
}
