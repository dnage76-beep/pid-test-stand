// Minimal host-side Arduino mock so radio_flight.ino and radio_ground.ino run on a PC.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <deque>
#include <vector>
#include <cstring>

extern uint32_t g_ms;
inline unsigned long millis() { return g_ms; }
inline void delay(unsigned long ms) { g_ms += ms; }
inline void delayMicroseconds(unsigned int) {}
#define OUTPUT 1
#define INPUT 0
#define HIGH 1
#define LOW 0
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
extern unsigned long g_echoUs;
inline unsigned long pulseIn(int, int, unsigned long timeout) { return g_echoUs > timeout ? 0 : g_echoUs; }
template <class A, class B> auto min(A a, B b) -> decltype(a < b ? a : b) { return a < b ? a : b; }
template <class A, class B> auto max(A a, B b) -> decltype(a > b ? a : b) { return a > b ? a : b; }
template <class T, class L, class H> T constrain(T x, L lo, H hi) { return x < lo ? lo : (x > hi ? hi : x); }
#define F(s) (s)

class String {
 public:
  std::string s;
  String() {}
  String(const char *c) : s(c) {}
  void trim() {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    s = (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
  }
  unsigned length() const { return s.size(); }
  long toInt() const { return atol(s.c_str()); }
  bool operator==(const char *c) const { return s == c; }
};

class MockSerial {
 public:
  std::string in, out;
  void begin(long) {}
  void setTimeout(long) {}
  int available() { return (int)in.size(); }
  int read() { if (in.empty()) return -1; char c = in[0]; in.erase(0, 1); return (unsigned char)c; }
  String readStringUntil(char t) {
    size_t p = in.find(t);
    std::string r = in.substr(0, p);
    in.erase(0, p == std::string::npos ? std::string::npos : p + 1);
    return String(r.c_str());
  }
  void print(const char *c) { out += c; }
  void print(char c) { out += c; }
  void print(bool b) { out += b ? "1" : "0"; }
  void print(int v) { out += std::to_string(v); }
  void print(unsigned int v) { out += std::to_string(v); }
  void print(long v) { out += std::to_string(v); }
  void print(unsigned long v) { out += std::to_string(v); }
  void print(unsigned char v) { out += std::to_string((int)v); }
  void print(double d, int digits = 2) { char b[32]; snprintf(b, 32, "%.*f", digits, d); out += b; }
  template <class T> void println(T v) { print(v); out += "\n"; }
  void println(double d, int digits) { print(d, digits); out += "\n"; }
  void println() { out += "\n"; }
};
