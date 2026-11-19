#include <Servo.h>

Servo esc;

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(50);
  esc.attach(9);
  esc.writeMicroseconds(1000);   // stopped
}

void loop() {
  int t = Serial.parseInt();     // type a number
  if (t >= 1000 && t <= 1600) {
    esc.writeMicroseconds(t);
    Serial.println(t);
  }
}
