#include <Servo.h>

Servo esc;
int throttle = 1000;               // 1000 = stopped

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(20);
  pinMode(7, OUTPUT);              // ultrasonic TRIG
  pinMode(8, INPUT);               // ultrasonic ECHO
  esc.attach(9);                   // ESC signal
  esc.writeMicroseconds(throttle);
}

void loop() {
  int t = Serial.parseInt();       // type a throttle 1000-1600 (1000 = stop)
  if (t >= 1000 && t <= 1600) throttle = t;
  esc.writeMicroseconds(throttle);

  digitalWrite(7, HIGH);
  delayMicroseconds(10);
  digitalWrite(7, LOW);
  float height = pulseIn(8, HIGH, 25000) * 0.0343 / 2;

  Serial.print("throttle_pct:");
  Serial.print((throttle - 1000) / 10);
  Serial.print(" height_cm:");
  Serial.println(height);
  delay(30);
}
