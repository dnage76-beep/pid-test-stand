#pragma once
#include "Arduino.h"
// Fake BMI160 at 0x68: chip id 0xD1, gyro x/y/z = 164/-328/1640 LSB (10/-20/100 dps at 16.4 LSB/dps), accel z = 16384 (1 g)
class TwoWire {
 public:
  uint8_t addr = 0, reg = 0; std::deque<uint8_t> buf; bool present = true;
  void begin() {}
  void setWireTimeout(int, bool) {}
  void beginTransmission(uint8_t a) { addr = a; }
  size_t write(uint8_t v) { reg = v; return 1; }
  uint8_t endTransmission(bool = true) { return (present && addr == 0x68) ? 0 : 2; }
  uint8_t requestFrom(uint8_t a, uint8_t n) {
    buf.clear();
    if (!present || a != 0x68) return 0;
    if (reg == 0x00) buf.push_back(0xD1);
    else if (reg == 0x0C) {
      int16_t v[6] = {164, -328, 1640, 0, 0, 16384};
      for (int i = 0; i < 6; i++) { buf.push_back(v[i] & 0xFF); buf.push_back((uint16_t)v[i] >> 8); }
    }
    while (buf.size() < n) buf.push_back(0);
    return n;
  }
  int available() { return (int)buf.size(); }
  int read() { if (buf.empty()) return -1; int v = buf.front(); buf.pop_front(); return v; }
};
extern TwoWire Wire;
