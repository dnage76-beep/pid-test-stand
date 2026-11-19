// Motor test: type a throttle (1000-1600) in Serial Monitor at 9600 baud. 0 = stop.
// ESC signal->D9, ESC black/brown->GND, ESC thin red wire not connected.

#include <Servo.h>

Servo esc;

void setup() {
  Serial.begin(9600);
  esc.attach(9);
  esc.writeMicroseconds(1000);  // minimum throttle so the ESC arms
  Serial.println("Plug in battery, wait for beeps, then type 1050, 1100...");
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    if (s.length() == 0) return;
    int t = s.toInt();
    if (t < 1000) t = 1000;
    if (t > 1600) t = 1600;     // safety cap
    esc.writeMicroseconds(t);
    Serial.println(t);
  }
}
