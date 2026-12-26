// Host simulation only. No Arduino headers or physical I2C bus.
#include "../src/speaker_health.h"
#include <stdio.h>
#include <stdlib.h>

static int checks;
#define CHECK(expr) do { ++checks; if(!(expr)){ \
  fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr);exit(1); } } while(0)

struct Bus {
  uint8_t codec[50]={};
  uint8_t dir=0x63,hiZ=0x08,out=0x72;
  int operations=0,writes=0,failAt=0,ignoreWrite=0;
  bool verifiedMute=false;
  Bus(){
    codec[2]=0x0a;codec[4]=0x3c;codec[23]=0x18;codec[25]=0x20;
    codec[39]=codec[42]=0xb8;codec[46]=codec[47]=0x21;
  }
  bool readRegister(uint8_t address,uint8_t reg,uint8_t *data,size_t size,uint32_t hz){
    CHECK(size==1 && hz==400000);
    if(++operations==failAt)return false;
    if(address==0x10){
      CHECK(reg<sizeof(codec));
      *data=codec[reg];
    }else{
      CHECK(address==0x43 && (reg==3 || reg==5 || reg==7));
      *data=reg==3?dir:reg==7?hiZ:out;
      if(reg==5)verifiedMute=!(out&2);
    }
    return true;
  }
  bool write(uint8_t address,uint8_t reg,uint8_t mask,uint32_t hz,bool set){
    CHECK(address==0x43 && mask==2 && hz==400000);
    CHECK((reg==3 && set) || ((reg==5 || reg==7) && !set));
    if(reg!=5)CHECK(verifiedMute && !(out&2));
    ++writes;
    if(++operations==failAt)return false;
    if(writes!=ignoreWrite){
      if(reg==5)out&=~2;
      if(reg==3)dir|=2;
      if(reg==7)hiZ&=~2;
    }
    return true;
  }
  bool bitOn(uint8_t a,uint8_t r,uint8_t m,uint32_t hz){return write(a,r,m,hz,true);}
  bool bitOff(uint8_t a,uint8_t r,uint8_t m,uint32_t hz){return write(a,r,m,hz,false);}
};

int main(){
  const uint8_t registers[]={2,4,23,25,26,27,39,42,46,47};
  for(auto reg:registers){
    Bus bus;
    bus.codec[reg]^=reg==25?4:1;
    CHECK(!isle::speakerRegisters(bus) && !bus.writes);
  }
  for(int fail=1;fail<=12;++fail){
    Bus bus;
    bus.failAt=fail;
    CHECK(!isle::speakerRegisters(bus) && !bus.writes);
  }
  // Vary every unrelated bit, both starting PA levels and all pin modes.
  for(int bits=0;bits<256;++bits)for(int mode=0;mode<4;++mode){
    Bus bus;
    uint8_t dir=bus.dir=(bits&~2)|((mode&1)<<1);
    uint8_t hiZ=bus.hiZ=((bits^0xff)&~2)|(mode&2);
    bus.out=bits;
    bool healthy=mode==1;
    CHECK(isle::speakerRegisters(bus)==healthy && !bus.writes);
    CHECK(isle::restoreSpeakerPin(bus));
    CHECK(bus.writes==(healthy?0:1+!(dir&2)+bool(hiZ&2)));
    CHECK(bus.dir==(dir|2) && bus.hiZ==(hiZ&~2));
    CHECK(bus.out==(healthy?bits:bits&~2));
    int writes=bus.writes;
    CHECK(isle::speakerRegisters(bus) && isle::restoreSpeakerPin(bus));
    CHECK(bus.writes==writes);
  }
  Bus damaged;
  damaged.dir&=~2;
  damaged.hiZ|=2;
  Bus repaired=damaged;
  CHECK(isle::restoreSpeakerPin(repaired) && repaired.writes==3);
  for(int fail=1;fail<=repaired.operations;++fail){
    Bus bus=damaged;
    bus.failAt=fail;
    CHECK(!isle::restoreSpeakerPin(bus));
    CHECK(bus.operations==fail);
    if(fail<=2)CHECK(!bus.writes);
  }
  for(int ignore=1;ignore<=3;++ignore){
    Bus bus=damaged;
    bus.ignoreWrite=ignore;
    CHECK(!isle::restoreSpeakerPin(bus));
    if(ignore==1)CHECK(bus.writes==1 && bus.dir==damaged.dir && bus.hiZ==damaged.hiZ);
  }
  printf("PASS %d speaker health checks\n",checks);
}
