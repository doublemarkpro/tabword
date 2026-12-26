// Offline simulation of the original Tab5's PI4IOE5V6408 and speaker channel.
#include "../src/headphones.h"
#include <stdio.h>
#include <stdlib.h>

static int checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

struct FakeBoard {
  struct Channel {
    bool playing = false, draining = false;
    int stops = 0;
    void stop(uint8_t ch) {
      CHECK(ch == 0);
      ++stops;
      if (!draining) playing = false;
    }
    bool isPlaying(uint8_t ch) const { CHECK(ch == 0); return playing; }
  } Speaker;

  struct Expander {
    uint8_t inputs = 0x7f, outputs = 0x76;
    int writes = 0, inputReads = 0;
    bool offline = false, failInput = false, failLatch = false;
    bool failWrite = false, ignoreWrite = false, plugDuringEnable = false;
    bool amp() const { return outputs & 2; }
    bool readRegister(uint8_t addr, uint8_t reg, uint8_t *out, size_t len, uint32_t freq) {
      CHECK(addr == 0x43 && (reg == 0x0f || reg == 5) && len == 1 && freq == 400000);
      inputReads += (reg == 0x0f);
      if (offline || (reg == 0x0f ? failInput : failLatch)) return false;
      *out = reg == 0x0f ? inputs : outputs;
      return true;
    }
    bool change(uint8_t addr, uint8_t reg, uint8_t mask, uint32_t hz, bool on) {
      CHECK(addr == 0x43 && reg == 5 && mask == 2 && hz == 400000);
      ++writes;
      if (offline || failWrite) return false;
      if (ignoreWrite) return true;
      outputs = on ? (outputs | mask) : (outputs & ~mask);
      if (on && plugDuringEnable) inputs |= 0x80;
      return true;
    }
    bool bitOn(uint8_t a, uint8_t r, uint8_t m, uint32_t hz) { return change(a,r,m,hz,true); }
    bool bitOff(uint8_t a, uint8_t r, uint8_t m, uint32_t hz) { return change(a,r,m,hz,false); }
  } In_I2C;

  void plug(bool plugged) { In_I2C.inputs = plugged ? 0x80 : 0x7f; }
};
using Route = isle::HeadphoneRoute<FakeBoard>;

static void startupAndMask() {
  // Every possible latch state, with and without a jack at startup.
  for (int value = 0; value < 256; ++value) {
    for (int inserted = 0; inserted <= 1; ++inserted) {
      Route r;
      FakeBoard b;
      auto &bus = b.In_I2C;
      CHECK(!r.ready() && !r.poll(0));
      b.plug(inserted);
      bus.outputs = value;
      CHECK(r.begin(b, 0) && r.ready() && !r.fault());
      CHECK(r.connected() == bool(inserted) && r.amplifier() == !inserted);
      CHECK(bus.outputs == ((value & ~2) | (inserted ? 0 : 2)));
      int writes = bus.writes;
      CHECK(!r.poll(20) && !r.poll(100));
      CHECK(bus.writes == writes && !b.Speaker.stops);
    }
  }
}

static void plugAndBounce(uint32_t t) {
  Route r;
  FakeBoard b;
  auto &bus = b.In_I2C;
  CHECK(r.begin(b, t) && r.amplifier());
  b.Speaker.playing = true;
  b.plug(true);
  CHECK(r.poll(t + 1) && r.connected() && r.ready());
  CHECK(!bus.amp() && !r.amplifier() && b.Speaker.playing && !b.Speaker.stops);
  // If another Speaker.begin() reasserts the PA, the next poll corrects it.
  bus.outputs |= 2;
  CHECK(!r.poll(t + 2) && !bus.amp());
  b.plug(false);
  CHECK(r.poll(t + 3) && !r.ready() && !r.fault() && !r.connected());
  CHECK(!b.Speaker.playing && b.Speaker.stops == 1 && !bus.amp());
  CHECK(!r.poll(t + 66) && !r.ready());
  b.plug(true);
  CHECK(r.poll(t + 70) && r.connected());
  b.plug(false);
  CHECK(r.poll(t + 71) && !r.ready() && b.Speaker.stops == 2);
  CHECK(!r.poll(t + 190) && !bus.amp() && !r.ready());
  CHECK(r.poll(t + 191) && bus.amp() && r.ready() && r.amplifier());
  CHECK(!r.poll(t + 192) && bus.amp());

  // A slow stop must not leak the old clip through the speaker after 120 ms.
  b.plug(true);
  CHECK(r.poll(t + 200));
  b.Speaker.playing = b.Speaker.draining = true;
  b.plug(false);
  CHECK(r.poll(t + 220) && !r.ready());
  CHECK(!r.poll(t + 340) && !bus.amp() && !r.ready());
  b.Speaker.playing = false;
  bus.plugDuringEnable = true;
  CHECK(r.poll(t + 350) && r.connected() && !bus.amp());
}

static void faults() {
  Route r;
  FakeBoard b;
  auto &bus = b.In_I2C;
  bus.offline = true;
  CHECK(!r.begin(b, 10) && !r.ready() && r.fault());
  CHECK(!r.poll(30) && !r.ready());
  bus.offline = false;
  CHECK(r.poll(50) && !r.ready() && !bus.amp());
  CHECK(!r.poll(169) && !r.ready());
  CHECK(r.poll(170) && r.amplifier());
  b.Speaker.playing = true;
  bus.failInput = true;
  CHECK(r.poll(180) && r.fault() && !bus.amp() && !b.Speaker.playing);
  b.plug(true);
  bus.failInput = false;
  CHECK(r.poll(190) && r.connected());
  b.Speaker.playing = true;
  bus.failLatch = true;
  CHECK(r.poll(200) && r.fault() && !r.ready() && !b.Speaker.playing);
  bus.failLatch = false;
  CHECK(r.poll(210) && r.ready() && r.connected());
  b.plug(false);
  CHECK(r.poll(220));
  bus.failWrite = true;
  CHECK(r.poll(340) && r.fault() && !bus.amp());
  bus.failWrite = false;
  CHECK(r.poll(350) && !r.ready());
  CHECK(r.poll(470) && r.amplifier());
  b.plug(true);
  b.Speaker.playing = true;
  bus.ignoreWrite = true;  // Accepted I2C transaction, but the latch did not change.
  CHECK(r.poll(480) && r.fault() && !r.ready() && !b.Speaker.playing);
  CHECK(bus.amp() && !r.amplifier());  // Unknown physical state is not a usable route.
  bus.ignoreWrite = false;
  CHECK(r.poll(490) && r.connected() && !bus.amp());
  b.Speaker.playing = true;
  bus.offline = true;
  CHECK(r.poll(500) && r.fault() && !b.Speaker.playing);
}

int main() {
  startupAndMask();
  plugAndBounce(0);
  plugAndBounce(UINT32_MAX - 100);  // millis() wrap during release.
  faults();
  printf("PASS headphone routing: 512 initial states, bouncing jack, 120 ms release, "
         "timer wrap, delayed stop, I2C faults and latch readback (%d checks)\n", checks);
}
