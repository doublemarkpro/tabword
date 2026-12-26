#pragma once
#include <stdint.h>

namespace isle {
namespace speaker_health {
// Original Tab5. PI4IOE5V6408 P1 is the active-high speaker enable.
constexpr uint8_t Expander=0x43, Direction=0x03, Latch=0x05, HighZ=0x07, PA=0x02;
constexpr uint32_t Hz=400000;

template<class Bus>
bool pins(Bus &bus,uint8_t &dir,uint8_t &hiZ){
  return bus.readRegister(Expander,Direction,&dir,1,Hz) &&
         bus.readRegister(Expander,HighZ,&hiZ,1,Hz);
}

template<class Bus>
bool muted(Bus &bus){
  uint8_t out=0;
  return bus.readRegister(Expander,Latch,&out,1,Hz) && !(out&PA);
}
}

// Check the ES8388 settings written by M5Unified 0.2.29 after Speaker.begin().
// Do not test the PA latch here. Headphones and a pending unplug need it low.
template<class Bus>
bool speakerRegisters(Bus &bus){
  using namespace speaker_health;
  static constexpr uint8_t expected[][2]={
    {2,0x0a},{4,0x3c},             // chip and DAC power
    {23,0x18},{25,0x20},           // 16-bit I2S, DAC unmuted
    {26,0x00},{27,0x00},           // digital attenuation
    {39,0xb8},{42,0xb8},           // left/right DAC mixers
    {46,0x21},{47,0x21}            // left/right output volume
  };
  for(const auto &pair:expected){
    uint8_t value=0;
    if(!bus.readRegister(0x10,pair[0],&value,1,Hz) || value!=pair[1])return false;
  }
  uint8_t dir=0,hiZ=0;
  return pins(bus,dir,hiZ) && (dir&PA) && !(hiZ&PA);
}

// Repair only P1. Check the low output latch before enabling the pin driver.
// The caller must poll the jack again before allowing any new playback.
template<class Bus>
bool restoreSpeakerPin(Bus &bus){
  using namespace speaker_health;
  uint8_t dir=0,hiZ=0;
  if(!pins(bus,dir,hiZ))return false;
  if((dir&PA) && !(hiZ&PA))return true;
  if(!bus.bitOff(Expander,Latch,PA,Hz) || !muted(bus))return false;
  if(!(dir&PA) && !bus.bitOn(Expander,Direction,PA,Hz))return false;
  if((hiZ&PA) && !bus.bitOff(Expander,HighZ,PA,Hz))return false;
  return pins(bus,dir,hiZ) && (dir&PA) && !(hiZ&PA) && muted(bus);
}
}
