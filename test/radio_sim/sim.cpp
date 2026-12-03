// Runs the real radio_flight.ino and radio_ground.ino together on a PC over a
// simulated nRF24 link and checks the safety behavior. Build/run: ./run.sh
#include "Arduino.h"
#include "RF24.h"
#include "Servo.h"
#include "Wire.h"
#include "SPI.h"

uint32_t g_ms = 0;
unsigned long g_echoUs = 1000;   // 1000 us echo = 17.1 cm
Air g_air;
TwoWire Wire;
int g_escMax = 0;

namespace flight { MockSerial Serial;
#include "../../firmware/radio_flight/radio_flight.ino"
}
namespace ground { MockSerial Serial;
#include "../../firmware/radio_ground/radio_ground.ino"
}

static int fails = 0, passes = 0;
static void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
  ok ? passes++ : fails++;
}

int escUs() { return flight::esc.us; }
bool escEverAbove1600 = false;

// Run both boards for ms milliseconds. Track the most the ESC got during the window.
int run(unsigned long ms) {
  int peak = 0;
  unsigned long end = g_ms + ms;
  while (g_ms < end) {
    flight::loop();
    ground::loop();
    if (escUs() > peak) peak = escUs();
    if (escUs() > 1600 || escUs() < 1000) escEverAbove1600 = true;
    g_ms++;
  }
  return peak;
}
void adam(const char *s) { ground::Serial.in += s; ground::Serial.in += "\n"; }
void derek(const char *s) { flight::Serial.in += s; flight::Serial.in += "\n"; }
bool has(const std::string &out, const char *s) { return out.find(s) != std::string::npos; }
std::string lastLine(const std::string &out) {   // last CSV (non-#) line
  size_t e = out.size();
  while (e > 0) {
    size_t s = out.rfind('\n', e - 2); s = (s == std::string::npos) ? 0 : s + 1;
    std::string l = out.substr(s, e - s);
    if (!l.empty() && l[0] != '#' && isdigit((unsigned char)l[0])) return l;
    if (s == 0) break;
    e = s;
  }
  return "";
}
int col(const std::string &line, int i) {        // integer value of column i
  size_t p = 0; for (int k = 0; k < i; k++) p = line.find(',', p) + 1;
  return atoi(line.c_str() + p);
}
double colf(const std::string &line, int i) {
  size_t p = 0; for (int k = 0; k < i; k++) p = line.find(',', p) + 1;
  return atof(line.c_str() + p);
}
void rebootFlight() {
  using namespace flight;
  remoteUs = MIN_US; outUs = MIN_US; latched = true; killed = false; linkUp = false;
  lastCmdMs = 0; lastSenseMs = 0; lastSeq = 0; memset(&telem, 0, sizeof(telem));
  setup();
}

int main() {
  srand(1);
  printf("sizeof Cmd=%d Telem=%d (max 32)\n", (int)sizeof(flight::Cmd), (int)sizeof(flight::Telem));
  check(sizeof(flight::Telem) <= 32 && sizeof(flight::Cmd) <= 32, "packets fit in 32 bytes");
  check(sizeof(flight::Telem) == sizeof(ground::Telem) && sizeof(flight::Cmd) == sizeof(ground::Cmd), "both sides agree on packet sizes");

  // 1. Boot
  flight::setup(); ground::setup();
  check(escUs() == 1000, "ESC gets 1000 us at power-up");
  run(300);
  check(has(flight::Serial.out, "# nRF24 OK") && has(ground::Serial.out, "# nRF24 OK"), "both radios report OK");
  check(has(flight::Serial.out, "# BMI160 OK"), "BMI160 found");
  check(has(flight::Serial.out, "# LINK UP") && has(ground::Serial.out, "# LINK UP"), "link comes up on both sides within 300 ms");
  check(!flight::latched, "flight unlatched by ground's initial 1000");
  check(escUs() == 1000, "motor still off after link up");
  std::string L = lastLine(ground::Serial.out);
  printf("     ground telemetry: %s\n", L.c_str());
  check(L.size() && col(L, 1) == 1000, "ground sees throttle 1000 in telemetry");
  check(L.size() && colf(L, 2) > 17.0 && colf(L, 2) < 17.3, "ground sees height 17.1 cm");
  check(L.size() && colf(L, 3) > 0.99 && colf(L, 3) < 1.01, "ground sees accZ 1.000 g");
  check(L.size() && colf(L, 4) == 10.0 && colf(L, 5) == -20.0 && colf(L, 6) == 100.0, "gyro scaled right (raw 164/-328/1640 = 10/-20/100 dps)");

  // 2. Throttle up with ramp
  adam("1300"); run(200);
  check(escUs() > 1000 && escUs() < 1300, "1300 ramps, not a jump (after 200 ms)");
  run(800);
  check(escUs() == 1300, "reaches 1300 within 1 s");
  L = lastLine(ground::Serial.out);
  printf("     link line: %s\n", L.c_str());
  check(L.size() && col(L, 9) == 100, "link quality 100% on a clean link");
  g_echoUs = 2000; run(200);
  L = lastLine(ground::Serial.out);
  check(L.size() && col(L, 1) == 1300 && colf(L, 2) > 34.0, "ground sees 1300 and new height 34.3 cm");

  // 3. Out-of-range input refused
  adam("1700"); run(300);
  check(escUs() == 1300 && has(ground::Serial.out, "Type 1000-1600"), "1700 rejected, stays 1300");
  adam("abc"); run(100);
  check(escUs() == 1300, "garbage input ignored");

  // 4. Adam stop is fast
  adam("s"); run(60);
  check(escUs() == 1000, "Adam's s stops motor within 60 ms");
  adam("1250"); run(1000);
  check(escUs() == 1250, "back up to 1250");

  // 5. Link loss -> failsafe + latch, no restart on reconnect
  unsigned long cut = g_ms;
  g_air.up = false;
  unsigned long offAt = 0;
  while (g_ms - cut < 1500) { run(1); if (!offAt && escUs() == 1000) offAt = g_ms; }
  printf("     motor off %lu ms after link cut\n", offAt - cut);
  check(offAt && offAt - cut <= 560, "link cut -> motor off within ~0.5 s");
  check(flight::latched && has(flight::Serial.out, "LINK LOST") && has(ground::Serial.out, "LINK LOST"), "both sides report LINK LOST, flight latched");
  check(ground::targetUs == 1000, "ground resets its throttle to 1000");
  g_air.up = true;
  int peak = run(2000);
  check(peak == 1000, "after reconnect motor stays off (no auto-restart)");
  check(!flight::latched, "reconnect unlatches only via ground's 1000");
  adam("1200"); run(1000);
  check(escUs() == 1200, "Adam can restart after reconnect");

  // 6. Adam types during an outage
  g_air.up = false; run(700);
  adam("1400"); run(100);
  check(has(ground::Serial.out, "No link: throttle not changed") && ground::targetUs == 1000, "throttle typed with no link is refused");
  g_air.up = true; peak = run(1000);
  check(peak == 1000, "still off after reconnect");

  // 7. Derek's kill
  adam("1300"); run(1200);
  check(escUs() == 1300, "running at 1300");
  derek("s"); run(5);
  check(escUs() == 1000, "Derek's s kills within 5 ms");
  adam("1500"); peak = run(1000);
  check(peak == 1000, "Adam can't override the kill");
  derek("go"); peak = run(1000);
  check(peak == 1000, "releasing kill does not restart motor");
  check(has(ground::Serial.out, "Flight is latched off"), "Adam is told to retype");
  adam("1200"); run(1000);
  check(escUs() == 1200, "Adam restarts after kill released");

  // 8. Flight Uno brownout/reboot while running (ground keeps sending 1200)
  g_air.up = false; run(700);       // radio silent while Uno resets
  g_air.up = true; rebootFlight();
  peak = run(2000);
  check(peak == 1000, "after flight reboot motor stays off");
  adam("1150"); run(800);
  check(escUs() == 1150, "Adam restarts after reboot");

  // 8b. Reboot shorter than the ground's loss timer (ground never sees LINK LOST, still at 1150)
  g_air.up = false; run(150); g_air.up = true; rebootFlight();
  peak = run(2000);
  check(peak == 1000, "quick flight reboot: motor stays off even though ground was still at 1150");
  check(ground::targetUs == 1000, "ground noticed the latch and reset to 1000");

  // 9. 30% packet loss: no false failsafe, throttle still follows
  adam("1300"); g_air.lossPct = 30;
  size_t lostBefore = std::count(flight::Serial.out.begin(), flight::Serial.out.end(), 'L');
  std::string before = flight::Serial.out;
  run(5000);
  bool falseLoss = flight::Serial.out.find("LINK LOST", before.size()) != std::string::npos;
  check(!falseLoss && escUs() == 1300, "30% packet loss: holds 1300, no false failsafe");
  L = lastLine(ground::Serial.out);
  printf("     link_pct at 30%% loss: %d\n", L.size() ? col(L, 9) : -1);
  (void)lostBefore;
  adam("s"); run(200);
  check(escUs() == 1000, "stop still works at 30% loss");
  g_air.lossPct = 0;

  // 10. Flight radio missing -> motor never runs
  flight::radio.present = false; rebootFlight();
  adam("1300"); peak = run(2000);
  check(peak == 1000 && has(flight::Serial.out, "nRF24 NOT FOUND"), "no flight radio: motor never runs, error printed");
  flight::radio.present = true; rebootFlight(); run(500);

  // 11. Ground radio missing
  ground::radio.present = false; ground::setup(); ground::radioOk = false;
  rebootFlight(); peak = run(2000);
  check(peak == 1000 && has(ground::Serial.out, "nRF24 NOT FOUND"), "no ground radio: motor off, error printed");
  ground::radio.present = true; ground::setup(); run(300);

  // 12. IMU missing does not break flight
  Wire.present = false; rebootFlight(); run(500); adam("1100"); run(1000);
  check(has(flight::Serial.out, "BMI160 NOT FOUND") && escUs() == 1100, "no IMU: still flies, warning printed");
  Wire.present = true;

  // 13. No echo
  g_echoUs = 0; run(200);
  L = lastLine(ground::Serial.out);
  check(L.size() && colf(L, 2) == -1.0, "no ultrasonic echo reported as -1");

  // 14. Terminal-style input: Enter sends CR only, characters arrive one at a time
  g_echoUs = 1000;
  int beforeTyping = ground::targetUs;
  ground::Serial.in += "1"; run(150); ground::Serial.in += "2"; run(150);
  ground::Serial.in += "5"; run(150); ground::Serial.in += "0"; run(150);
  check(ground::targetUs == beforeTyping, "half-typed number is not acted on before Enter");
  ground::Serial.in += "\r"; run(1000);
  check(escUs() == 1250, "slow typing + CR-only Enter sets 1250");
  ground::Serial.in += "s\r\n"; run(60);
  check(escUs() == 1000, "CRLF stop works");
  flight::Serial.in += "s\r"; run(5);
  check(flight::killed, "Derek's kill works with CR-only Enter");
  flight::Serial.in += "go\r"; run(100);

  check(!escEverAbove1600, "ESC pulse always within 1000-1600 us over the whole run");
  check(g_escMax <= 1600, "ESC max ever sent <= 1600");

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
