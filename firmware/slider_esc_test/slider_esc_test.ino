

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
