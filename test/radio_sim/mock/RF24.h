// Host mock of the TMRh20 RF24 API subset the sketches use, with real nRF24
// semantics that matter here: 3-deep RX FIFO (PRX does not ACK when full),
// 3-deep ACK-payload FIFO sent with the next ACK, auto-ack, settings must match.
#pragma once
#include "Arduino.h"

enum rf24_datarate_e { RF24_1MBPS, RF24_2MBPS, RF24_250KBPS };
enum rf24_pa_dbm_e { RF24_PA_MIN, RF24_PA_LOW, RF24_PA_HIGH, RF24_PA_MAX };

struct Pkt { std::vector<uint8_t> d; };

class RF24;
struct Air {
  bool up = true;          // false = out of range / unplugged
  int lossPct = 0;         // random packet loss
  std::vector<RF24 *> radios;
};
extern Air g_air;

class RF24 {
 public:
  bool present = true;     // set false to simulate a missing/miswired radio
  bool on = false, listening = false, autoAck = false, dpl = false, ackPl = false;
  uint8_t ch = 76; int rate = RF24_1MBPS;
  std::string txAddr, rxAddr1;
  std::deque<Pkt> rx, ackq;

  RF24(int, int) { g_air.radios.push_back(this); }
  bool begin() { on = present; rx.clear(); ackq.clear(); listening = false; return on; }
  bool isChipConnected() { return present; }
  void setChannel(uint8_t c) { ch = c; }
  void setDataRate(rf24_datarate_e r) { rate = r; }
  void setPALevel(rf24_pa_dbm_e) {}
  void setAutoAck(bool a) { autoAck = a; }
  void enableDynamicPayloads() { dpl = true; }
  void enableAckPayload() { ackPl = dpl = true; }
  void setRetries(uint8_t, uint8_t) {}
  void openWritingPipe(const uint8_t *a) { txAddr = std::string((const char *)a, 5); }
  void openReadingPipe(uint8_t p, const uint8_t *a) { if (p == 1) rxAddr1 = std::string((const char *)a, 5); }
  void startListening() { listening = true; }
  void stopListening() { listening = false; }
  void flush_tx() { ackq.clear(); }
  bool available() { return on && !rx.empty(); }
  bool available(uint8_t *p) { if (!available()) return false; *p = 1; return true; }
  uint8_t getDynamicPayloadSize() { return rx.empty() ? 0 : (uint8_t)rx.front().d.size(); }
  void read(void *buf, uint8_t len) {
    if (rx.empty()) return;
    memcpy(buf, rx.front().d.data(), min((size_t)len, rx.front().d.size()));
    rx.pop_front();
  }
  bool writeAckPayload(uint8_t, const void *buf, uint8_t len) {
    if (!on || !ackPl || ackq.size() >= 3) return false;
    Pkt k; k.d.assign((const uint8_t *)buf, (const uint8_t *)buf + len); ackq.push_back(k);
    return true;
  }
  bool write(const void *buf, uint8_t len) {
    if (!on || listening) return false;
    g_ms += 1;                                            // air time + ACK wait
    for (RF24 *r : g_air.radios) {
      if (r == this || !r->on || !r->listening) continue;
      if (r->rxAddr1 != txAddr || r->ch != ch || r->rate != rate || r->dpl != dpl) continue;
      if (!g_air.up || (rand() % 100) < g_air.lossPct) { g_ms += 5; return false; }
      if (r->rx.size() >= 3) { g_ms += 5; return false; } // PRX FIFO full: no ACK
      Pkt k; k.d.assign((const uint8_t *)buf, (const uint8_t *)buf + len); r->rx.push_back(k);
      if (!r->ackq.empty()) { rx.push_back(r->ackq.front()); r->ackq.pop_front(); }
      return true;
    }
    g_ms += 5;
    return false;
  }
};
