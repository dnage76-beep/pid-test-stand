// Step 2: arm the ESC and spin the EDF from the Arduino. Find hover throttle.
// Wiring: ESC signal -> D9, ESC signal ground -> Arduino GND,
//         ESC red BEC wire -> NOT connected (Arduino powered by USB).
// Serial Monitor at 115200, line ending "Newline".
// Commands:  a number 1000-2000 = set throttle pulse in microseconds
//            0 or s = stop (1000 us)
// Ultrasonic stays on D7/D8 so you can watch height while you raise throttle.

#include <Servo.h>

const int ESC_PIN = 9;
const int TRIG_PIN = 7;
const int ECHO_PIN = 8;
const int MIN_US = 1000;
const int MAX_US = 1600;   // safety cap for testing; raise only if it can't lift

Servo esc;
int throttle = MIN_US;

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000UL);
  return us ? us * 0.0343f / 2.0f : -1;
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  esc.attach(ESC_PIN, 1000, 2000);
  esc.writeMicroseconds(MIN_US);   // hold minimum so the ESC arms
  Serial.println("Arming: plug in the battery now. Wait for the ESC beeps, then type a throttle.");
  Serial.println("ms,throttle_us,height_cm");
}

void loop() {
  if (Serial.available()) {
    String in = Serial.readStringUntil('\n'); in.trim();
    if (in == "s" || in == "0") throttle = MIN_US;
    else if (in.length()) throttle = constrain(in.toInt(), MIN_US, MAX_US);
  }
  esc.writeMicroseconds(throttle);
  Serial.print(millis()); Serial.print(",");
  Serial.print(throttle); Serial.print(",");
  Serial.println(readDistanceCm());
  delay(50);
}
