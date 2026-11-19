#include <Servo.h>

Servo esc;
const int TRIG = 7, ECHO = 8;

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(20);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  esc.attach(9);
  esc.writeMicroseconds(1000);   // stopped
}

void loop() {
  int t = Serial.parseInt();     // type a number
  if (t >= 1000 && t <= 1600) {
    esc.writeMicroseconds(t);
    Serial.println(t);
  }

  digitalWrite(TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  float cm = pulseIn(ECHO, HIGH, 25000) * 0.0343 / 2;
  Serial.print("d ");
  Serial.println(cm);
  delay(30);
}
