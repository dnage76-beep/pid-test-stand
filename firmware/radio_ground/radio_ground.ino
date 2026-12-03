// ==================== FOR ADAM: this is the sketch for your Arduino ====================
// Easiest install: double-click FOR-ADAM/install-windows.bat (or install-mac.command).
// It installs everything, uploads this sketch and opens the monitor.
// ========================================================================================
//
// GROUND side (Adam's laptop -> USB -> Uno with only an nRF24L01+ on it).
// Sends throttle commands to the flight Uno 20 times a second and prints the
// telemetry that comes back in each radio ACK.
//
// PIN MAP (same radio wiring as the flight Uno; nothing else is connected)
//   nRF24L01+  VCC->3.3V GND->GND CE->D6 CSN->D10 SCK->D13 MOSI->D11 MISO->D12 IRQ empty
//              10-100 uF cap across nRF VCC/GND, stripe (-) to GND
//
// Library: RF24 by TMRh20 (Library Manager). Serial Monitor 115200, "Newline".
// Type: 1000-1600 = throttle (us)   s or 0 = STOP
//
// If the link drops for 500 ms, this side resets its throttle to 1000 and the
// flight side latches the motor off. After the link returns you must type a
// throttle again; the motor never restarts by itself.

#include <SPI.h>
#include <RF24.h>

// ---- must match radio_flight.ino ----
const uint8_t PROTO_VER = 1;
const uint8_t RADIO_ADDR[6] = "EDF01";
const uint8_t RADIO_CH = 108;
struct __attribute__((packed)) Cmd {
  uint8_t  ver;
  uint8_t  seq;
  uint16_t throttle_us;
};
struct __attribute__((packed)) Telem {
  uint8_t  ver;
  uint8_t  cmdSeq;
  uint32_t ms;
  uint16_t throttle_us;
  int16_t  height_mm;
  int16_t  accZ_mg;
  int16_t  gx10, gy10, gz10;
  uint8_t  status;
};
// --------------------------------------

const int CE_PIN = 6, CSN_PIN = 10;
const int MIN_US = 1000, MAX_US = 1600;
const unsigned long SEND_MS = 50;
const uint8_t LOST_AFTER = 10;           // 10 misses x 50 ms = 500 ms

RF24 radio(CE_PIN, CSN_PIN);
bool radioOk = false, linkUp = false;
int targetUs = MIN_US;
uint8_t seq = 0, misses = 0, okWindow = 0, sentWindow = 0, quality = 100;
unsigned long lastSendMs = 0;
uint8_t printEvery = 0;

// Collects typed characters until Enter (CR or LF), so it works the same in the
// Arduino IDE Serial Monitor and in the terminal monitor the installer opens.
void handleLine(const char *in);
void handleSerial() {
  static char buf[16];
  static uint8_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') { if (n) { buf[n] = 0; handleLine(buf); n = 0; } }
    else if (ch != ' ' && n < sizeof(buf) - 1) buf[n++] = ch;
  }
}

void handleLine(const char *in) {
  if (!strcmp(in, "s") || !strcmp(in, "S") || !strcmp(in, "0")) { targetUs = MIN_US; Serial.println(F("# STOP sent")); return; }
  long v = atol(in);
  if (v < MIN_US || v > MAX_US) { Serial.println(F("# Type 1000-1600, or s to stop")); return; }
  if (!linkUp) { Serial.println(F("# No link: throttle not changed")); return; }
  targetUs = v;
  Serial.print(F("# Throttle -> ")); Serial.println(targetUs);
}

void printTelem(const Telem &t) {
  Serial.print(t.ms); Serial.print(',');
  Serial.print(t.throttle_us); Serial.print(',');
  Serial.print(t.height_mm < 0 ? -1.0 : t.height_mm / 10.0, 1); Serial.print(',');
  Serial.print(t.accZ_mg / 1000.0, 3); Serial.print(',');
  Serial.print(t.gx10 / 10.0, 1); Serial.print(',');
  Serial.print(t.gy10 / 10.0, 1); Serial.print(',');
  Serial.print(t.gz10 / 10.0, 1); Serial.print(',');
  Serial.print((t.status >> 1) & 1); Serial.print(',');
  Serial.print((t.status >> 2) & 1); Serial.print(',');
  Serial.println(quality);
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);
  radioOk = radio.begin() && radio.isChipConnected();
  if (radioOk) {
    radio.setChannel(RADIO_CH);
    radio.setDataRate(RF24_1MBPS);
    radio.setPALevel(RF24_PA_LOW);
    radio.setAutoAck(true);
    radio.enableDynamicPayloads();
    radio.enableAckPayload();
    radio.setRetries(3, 5);              // 1 ms apart, 5 tries: a send never blocks > ~7 ms
    radio.openWritingPipe(RADIO_ADDR);
    radio.stopListening();
  }
  Serial.println(F("# FOR ADAM: ground station (radio_ground v1)"));
  Serial.println(radioOk ? F("# nRF24 OK, waiting for flight Uno...") : F("# nRF24 NOT FOUND: check 3.3V, CE->D6, CSN->D10, SCK->D13, MOSI->D11, MISO->D12"));
  Serial.println(F("# Type 1000-1600 = throttle, s = STOP"));
  Serial.println(F("ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps,latched,killed,link_pct"));
}

void loop() {
  handleSerial();
  if (!radioOk) return;

  unsigned long now = millis();
  if (now - lastSendMs < SEND_MS) return;
  lastSendMs = now;

  Cmd c = { PROTO_VER, ++seq, (uint16_t)targetUs };
  bool ok = radio.write(&c, sizeof(c));

  if (ok) okWindow++;
  if (++sentWindow >= 20) { quality = okWindow * 5; okWindow = 0; sentWindow = 0; }  // % over last 1 s

  if (ok) {
    misses = 0;
    if (!linkUp) { linkUp = true; Serial.println(F("# LINK UP")); }
    Telem t;
    bool got = false;
    while (radio.available()) {
      uint8_t len = radio.getDynamicPayloadSize();
      if (len == sizeof(Telem)) { radio.read(&t, sizeof(t)); got = (t.ver == PROTO_VER); }
      else { uint8_t junk[32]; radio.read(junk, len > 32 ? 32 : len); }
    }
    if (got && (t.status & 2) && targetUs > MIN_US) {
      // Flight latched (link blip or Derek's kill released): send stop so it unlatches.
      targetUs = MIN_US;
      Serial.println(F("# Flight is latched off: sent 1000. Retype throttle."));
    }
    if (got && ++printEvery >= 2) { printEvery = 0; printTelem(t); }   // 10 lines/s
  } else if (++misses >= LOST_AFTER && linkUp) {
    linkUp = false;
    targetUs = MIN_US;
    Serial.println(F("# LINK LOST: throttle reset to 1000. Retype throttle after LINK UP."));
  }
}
