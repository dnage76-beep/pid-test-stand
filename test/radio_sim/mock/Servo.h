#pragma once
#include "Arduino.h"
extern int g_escMax;  // highest pulse ever sent, for the safety checks
class Servo {
 public:
  int us = -1;
  void attach(int, int, int) {}
  void writeMicroseconds(int v) { us = v; if (v > g_escMax) g_escMax = v; }
};
