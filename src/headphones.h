#pragma once
#include <stdint.h>
#ifdef ARDUINO
#include <Arduino.h>
#include <M5Unified.h>
#endif

namespace isle {
// Original Tab5, J5 on sheet 3 of the schematic. The jack and NS4150B
// share HPOUT_L. Keep the ES8388 running and gate only the speaker PA.
// Board is M5Unified on hardware or the same small interface in host tests.
template<class Board>
class HeadphoneRoute {
  enum class Route : uint8_t { Off, Speaker, Phones, Unplugging, Fault };
  static constexpr uint8_t Addr = 0x43, Input = 0x0f, Output = 0x05;
  static constexpr uint8_t Detect = 0x80, Enable = 0x02;
  static constexpr uint32_t BusHz = 400000, ReleaseMs = 120;
  Route state = Route::Off;
  uint32_t removedAt = 0;
  Board *device = nullptr;

  bool readBit(uint8_t reg, uint8_t mask, bool &high) {
    uint8_t bits = 0;
    if (!device->In_I2C.readRegister(Addr, reg, &bits, 1, BusHz)) return false;
    high = (bits & mask) != 0;
    return true;
  }

  bool setAmp(bool on) {
    bool level;
    if (!readBit(Output, Enable, level)) return false;
    if (level == on) return true;
    // M5GFX masks the update under the I2C lock. Other pins include resets.
    auto &bus = device->In_I2C;
    const bool ok = on ? bus.bitOn(Addr, Output, Enable, BusHz)
                       : bus.bitOff(Addr, Output, Enable, BusHz);
    return ok && readBit(Output, Enable, level) && level == on;
  }

  Route muteOnError() {
    // The physical PA state is unknown if the bus is unavailable. Stop the
    // source as well, and do not allow a new clip until a route is verified.
    if (state != Route::Fault || device->Speaker.isPlaying(0))
      device->Speaker.stop(0);
    device->In_I2C.bitOff(Addr, Output, Enable, BusHz);
    return Route::Fault;
  }

  Route sample(uint32_t now) {
    bool inserted;
    if (!readBit(Input, Detect, inserted)) return muteOnError();
    if (inserted) return setAmp(false) ? Route::Phones : muteOnError();

    if (state == Route::Phones || state == Route::Fault) {
      if (state == Route::Phones) device->Speaker.stop(0);
      removedAt = now;
      return setAmp(false) ? Route::Unplugging : muteOnError();
    }
    if (state == Route::Unplugging &&
        (uint32_t(now - removedAt) < ReleaseMs || device->Speaker.isPlaying(0))) {
      return setAmp(false) ? Route::Unplugging : muteOnError();
    }

    if (!setAmp(true)) return muteOnError();
    // Re-check the jack on an unmute edge, before allowing playback.
    if (state != Route::Speaker) {
      if (!readBit(Input, Detect, inserted)) return muteOnError();
      if (inserted) return setAmp(false) ? Route::Phones : muteOnError();
    }
    return Route::Speaker;
  }

 public:
  bool begin(Board &board, uint32_t now) {
    device = &board;
    state = Route::Off;
    poll(now);
    return ready();
  }

  // Call from one task, both periodically and immediately before playRaw().
  // true means the UI or output volume may need refreshing.
  bool poll(uint32_t now) {
    if (!device) return false;
    const Route previous = state;
    state = sample(now);
    return state != previous;
  }
  bool connected() const { return state == Route::Phones; }
  bool amplifier() const { return state == Route::Speaker; }
  bool ready() const { return connected() || amplifier(); }
  bool fault() const { return state == Route::Fault; }
};

#ifdef ARDUINO
class Headphones final : public HeadphoneRoute<m5::M5Unified> {
  using BaseRoute = HeadphoneRoute<m5::M5Unified>;
 public:
  bool begin() {
    // M5.Speaker.begin() configures the codec and unconditionally enables P1.
    // Always check the jack after that call, before playing any samples.
    return M5.getBoard() == m5::board_t::board_M5Tab5 && BaseRoute::begin(M5, millis());
  }
  bool poll() { return BaseRoute::poll(millis()); }
};
#endif
}
