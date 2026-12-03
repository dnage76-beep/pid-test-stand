// FLIGHT side (Derek's laptop -> USB -> flight Uno on the stand).
// Receives throttle commands from Adam's ground station over nRF24L01+,
// sends telemetry back in the radio ACK, and drives the ESC.
//
// PIN MAP (matches "Arduino Uno Wiring Diagram.png" on Drive)
//   nRF24L01+  VCC->3.3V GND->GND CE->D6 CSN->D10 SCK->D13 MOSI->D11 MISO->D12 IRQ empty
//              10-100 uF cap across nRF VCC/GND, stripe (-) to GND
//   HC-SR04    VCC->5V GND->GND TRIG->D7 ECHO->D8
//   BMI160     VIN->3.3V GND->GND SCL->A5 SDA->A4
//   ESC        signal->D5 ground->GND red BEC->unconnected  (moved from D9)
//
// Library: RF24 by TMRh20 (Library Manager). Serial Monitor 115200, "Newline".
// Derek's keys:  s = KILL (motor off, ignores Adam)   go = release kill
//
// SAFETY
//   * No command from ground for 500 ms -> motor off and LATCHED off.
//     Latch clears only when ground sends 1000 (stop), so the motor never
//     restarts by itself when the link comes back.
//   * Boots latched, so Adam must send stop before any throttle works.
//   * Throttle capped at 1600 us and ramped at most 400 us/s upward;
//     going down/stop is immediate.

#include <SPI.h>
#include <RF24.h>
#include <Wire.h>
#include <Servo.h>

// ---- must match radio_ground.ino ----
const uint8_t PROTO_VER = 1;
const uint8_t RADIO_ADDR[6] = "EDF01";
const uint8_t RADIO_CH = 108;            // 2.508 GHz, above Wi-Fi channels
struct __attribute__((packed)) Cmd {
  uint8_t  ver;
  uint8_t  seq;
  uint16_t throttle_us;                  // 1000 = stop
};
struct __attribute__((packed)) Telem {
  uint8_t  ver;
  uint8_t  cmdSeq;                       // last command seq received
  uint32_t ms;
  uint16_t throttle_us;                  // what the ESC is actually getting
  int16_t  height_mm;                    // -1 = no echo
  int16_t  accZ_mg;
  int16_t  gx10, gy10, gz10;             // deg/s * 10
  uint8_t  status;                       // bit0 imuOk, bit1 latched, bit2 Derek kill
};
// --------------------------------------

const int CE_PIN = 6, CSN_PIN = 10;
const int TRIG_PIN = 7, ECHO_PIN = 8, ESC_PIN = 5;   // ESC signal on D5
const int MIN_US = 1000, MAX_US = 1600;
const unsigned long FAILSAFE_MS = 500, SENSE_MS = 50;
const int RAMP_UP_PER_TICK = 20;         // us per 50 ms = 400 us/s

RF24 radio(CE_PIN, CSN_PIN);
Servo esc;
uint8_t BMI = 0x68;
bool imuOk = false, radioOk = false;

int remoteUs = MIN_US;                   // what ground asked for
int outUs = MIN_US;                      // what ESC gets
bool latched = true;                     // failsafe latch
bool killed = false;                     // Derek's local kill
bool linkUp = false;
unsigned long lastCmdMs = 0, lastSenseMs = 0, rateWindowMs = 0;
uint8_t lastSeq = 0;
int adamUs = -1;                         // last throttle value Adam's ground station sent
uint16_t cmdCount = 0, cmdHz = 0;        // commands received per second
Telem telem;

// ---------- BMI160 (raw I2C) ----------
void bmiWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(BMI); Wire.write(reg); Wire.write(val); Wire.endTransmission();
}
uint8_t bmiRead8(uint8_t reg) {
  Wire.beginTransmission(BMI); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(BMI, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0;
}
bool bmiInit() {
  BMI = 0x68;
  if (bmiRead8(0x00) != 0xD1) { BMI = 0x69; if (bmiRead8(0x00) != 0xD1) return false; }
  bmiWrite(0x7E, 0x11); delay(5);        // accel normal (+-2 g)
  bmiWrite(0x7E, 0x15); delay(80);       // gyro normal (+-2000 dps)
  return true;
}
void bmiReadAll(int16_t &gx10, int16_t &gy10, int16_t &gz10, int16_t &azMg) {
  Wire.beginTransmission(BMI); Wire.write(0x0C); Wire.endTransmission(false);
  if (Wire.requestFrom(BMI, (uint8_t)12) != 12) return;
  int16_t v[6];
  for (int i = 0; i < 6; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); v[i] = (int16_t)(hi << 8 | lo); }
  gx10 = (int16_t)(v[0] * 100L / 164); gy10 = (int16_t)(v[1] * 100L / 164); gz10 = (int16_t)(v[2] * 100L / 164);   // 16.4 LSB per deg/s
  azMg = (int16_t)(v[5] * 1000L / 16384);
}

int16_t readHeightMm() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 25000UL);   // ~4 m max
  return us ? (int16_t)(us * 343UL / 2000UL) : -1;
}

void loadAck() {
  if (!radioOk) return;
  telem.ver = PROTO_VER;
  telem.cmdSeq = lastSeq;
  telem.throttle_us = outUs;
  telem.status = (imuOk ? 1 : 0) | (latched ? 2 : 0) | (killed ? 4 : 0);
  radio.flush_tx();                       // keep only the newest telemetry queued
  radio.writeAckPayload(1, &telem, sizeof(telem));
}

void handleLine(const char *in);
void handleSerial() {                    // collect typed characters until Enter (CR or LF)
  static char buf[16];
  static uint8_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') { if (n) { buf[n] = 0; handleLine(buf); n = 0; } }
    else if (ch != ' ' && n < sizeof(buf) - 1) buf[n++] = ch;
  }
}

void handleLine(const char *in) {
  if (!strcmp(in, "s") || !strcmp(in, "S")) { killed = true; Serial.println(F("# KILL: motor off, Adam ignored. Type go to release.")); }
  else if (!strcmp(in, "go")) { killed = false; latched = true; Serial.println(F("# Kill released. Adam must send 1000 (stop) before throttle works.")); }
}

void handleRadio() {
  if (!radioOk) return;
  uint8_t pipe;
  while (radio.available(&pipe)) {
    Cmd c;
    uint8_t len = radio.getDynamicPayloadSize();
    if (len != sizeof(Cmd)) { radio.read(&c, len > 32 ? 32 : len); continue; }  // drop junk
    radio.read(&c, sizeof(c));
    if (c.ver != PROTO_VER) continue;
    lastCmdMs = millis();
    lastSeq = c.seq;
    cmdCount++;
    if ((int)c.throttle_us != adamUs) {  // log every change Adam makes
      adamUs = c.throttle_us;
      Serial.print(F("# ADAM sent ")); Serial.print(adamUs);
      if (killed) Serial.println(F("  (ignored: Derek kill is on)"));
      else if (latched && adamUs > MIN_US) Serial.println(F("  (ignored: latched, Adam must send 1000 first)"));
      else Serial.println();
    }
    if (!linkUp) { linkUp = true; Serial.println(F("# LINK UP")); }
    if (c.throttle_us <= MIN_US) { remoteUs = MIN_US; if (latched) { latched = false; Serial.println(F("# Unlatched by ground stop.")); } }
    else if (!latched) remoteUs = constrain((int)c.throttle_us, MIN_US, MAX_US);
    loadAck();
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);
  esc.attach(ESC_PIN, 1000, 2000);
  esc.writeMicroseconds(MIN_US);         // ESC sees low throttle first, so it arms
  pinMode(TRIG_PIN, OUTPUT); pinMode(ECHO_PIN, INPUT);
  Wire.begin();
  Wire.setWireTimeout(3000, true);       // a loose IMU wire can't hang the loop
  imuOk = bmiInit();

  radioOk = radio.begin() && radio.isChipConnected();
  if (radioOk) {
    radio.setChannel(RADIO_CH);
    radio.setDataRate(RF24_1MBPS);
    radio.setPALevel(RF24_PA_LOW);       // bench range; LOW is kinder to the 3.3V pin
    radio.setAutoAck(true);
    radio.enableDynamicPayloads();
    radio.enableAckPayload();
    radio.openReadingPipe(1, RADIO_ADDR);
    radio.startListening();
    loadAck();
  }
  Serial.println(F("# FLIGHT radio_flight v1"));
  Serial.println(radioOk ? F("# nRF24 OK") : F("# nRF24 NOT FOUND: check 3.3V, CE->D6, CSN->D10, SCK->D13, MOSI->D11, MISO->D12. Motor stays off."));
  Serial.println(imuOk ? F("# BMI160 OK") : F("# BMI160 NOT FOUND (height still works)"));
  Serial.println(F("# Keys: s = KILL, go = release"));
  Serial.println(F("ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps,link,latched,killed,adam_us,cmd_hz"));
}

void loop() {
  handleSerial();
  handleRadio();

  unsigned long now = millis();
  if (linkUp && now - lastCmdMs > FAILSAFE_MS) {
    linkUp = false; latched = true; remoteUs = MIN_US;
    Serial.println(F("# LINK LOST: motor off and latched until ground sends 1000"));
  }
  if (!linkUp) remoteUs = MIN_US;

  int target = (killed || latched) ? MIN_US : remoteUs;
  if (target <= outUs) outUs = target;                     // down/stop: immediate
  esc.writeMicroseconds(outUs);

  if (now - rateWindowMs >= 1000) { cmdHz = cmdCount; cmdCount = 0; rateWindowMs = now; }

  if (now - lastSenseMs >= SENSE_MS) {
    lastSenseMs = now;
    if (target > outUs) outUs = min(target, outUs + RAMP_UP_PER_TICK);
    esc.writeMicroseconds(outUs);

    telem.ms = now;
    telem.height_mm = readHeightMm();
    if (imuOk) {
      int16_t gx = telem.gx10, gy = telem.gy10, gz = telem.gz10, az = telem.accZ_mg;
      bmiReadAll(gx, gy, gz, az);
      telem.gx10 = gx; telem.gy10 = gy; telem.gz10 = gz; telem.accZ_mg = az;
    }
    loadAck();

    Serial.print(now); Serial.print(',');
    Serial.print(outUs); Serial.print(',');
    Serial.print(telem.height_mm < 0 ? -1.0 : telem.height_mm / 10.0, 1); Serial.print(',');
    Serial.print(telem.accZ_mg / 1000.0, 3); Serial.print(',');
    Serial.print(telem.gx10 / 10.0, 1); Serial.print(',');
    Serial.print(telem.gy10 / 10.0, 1); Serial.print(',');
    Serial.print(telem.gz10 / 10.0, 1); Serial.print(',');
    Serial.print(linkUp); Serial.print(',');
    Serial.print(latched); Serial.print(',');
    Serial.print(killed); Serial.print(',');
    Serial.print(adamUs); Serial.print(',');
    Serial.println(cmdHz);
  }
}
