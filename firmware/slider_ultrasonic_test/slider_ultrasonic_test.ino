// Step 1: HC-SR04 ultrasonic sensor check for the translational (slider) stand.
// Wiring (Arduino Uno):
//   HC-SR04 VCC  -> 5V
//   HC-SR04 GND  -> GND
//   HC-SR04 TRIG -> D7
//   HC-SR04 ECHO -> D8
// D9 is reserved for the fan ESC signal in the next step.
// Open Serial Monitor (or Serial Plotter) at 115200 baud.

const int TRIG_PIN = 7;
const int ECHO_PIN = 8;

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000UL); // ~5 m timeout
  if (us == 0) return -1;                               // no echo
  return us * 0.0343f / 2.0f;                           // speed of sound, round trip
}

// Median of 5 readings rejects the occasional bad echo.
float readMedianCm() {
  float r[5];
  for (int i = 0; i < 5; i++) { r[i] = readDistanceCm(); delay(10); }
  for (int i = 1; i < 5; i++)
    for (int j = i; j > 0 && r[j] < r[j - 1]; j--) { float t = r[j]; r[j] = r[j - 1]; r[j - 1] = t; }
  return r[2];
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  Serial.println("raw_cm,median_cm");
}

void loop() {
  float raw = readDistanceCm();
  float med = readMedianCm();
  Serial.print(raw); Serial.print(","); Serial.println(med);
  delay(20);
}
