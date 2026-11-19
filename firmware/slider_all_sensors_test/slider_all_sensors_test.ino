// Full slider rig check: ultrasonic height + BMI160 IMU + ESC throttle.
// No extra libraries needed (BMI160 read over raw I2C).
//
// PIN MAP (Arduino Uno)
//   HC-SR04  VCC->5V   GND->GND   TRIG->D7   ECHO->D8
//   BMI160   VIN->3.3V GND->GND   SCL->A5    SDA->A4   (CS and SAO can stay unconnected)
//   ESC      signal->D9  ground->GND  red BEC->unconnected (Arduino on USB)
//   ESC      3 motor wires->EDF motor, thick red/black->2S LiPo
//
// Serial Monitor 115200, line ending "Newline".
// Type 1000-1600 to set throttle (us), s or 0 to stop.
// Output: ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps

#include <Wire.h>
#include <Servo.h>

const int TRIG_PIN = 7, ECHO_PIN = 8, ESC_PIN = 9;
const int MIN_US = 1000, MAX_US = 1600;   // safety cap while testing
uint8_t BMI = 0x68;                       // 0x68 if SAO->GND, 0x69 if SAO high; auto-detected

Servo esc;
int throttle = MIN_US;
bool imuOk = false;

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
  if (bmiRead8(0x00) != 0xD1) { BMI = 0x69; if (bmiRead8(0x00) != 0xD1) return false; } // chip ID
  bmiWrite(0x7E, 0x11); delay(5);           // accel normal mode (+-2 g)
  bmiWrite(0x7E, 0x15); delay(80);          // gyro normal mode (+-2000 dps)
  return true;
}

// gyro x,y,z then accel x,y,z (12 bytes from 0x0C)
void bmiReadAll(float &gx, float &gy, float &gz, float &az) {
  Wire.beginTransmission(BMI); Wire.write(0x0C); Wire.endTransmission(false);
  Wire.requestFrom(BMI, (uint8_t)12);
  int16_t v[6];
  for (int i = 0; i < 6; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); v[i] = (int16_t)(hi << 8 | lo); }
  gx = v[0] / 16.4f; gy = v[1] / 16.4f; gz = v[2] / 16.4f;
  az = v[5] / 16384.0f;
}

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000UL);
  return us ? us * 0.0343f / 2.0f : -1;
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT); pinMode(ECHO_PIN, INPUT);
  esc.attach(ESC_PIN, 1000, 2000);
  esc.writeMicroseconds(MIN_US);
  Wire.begin();
  imuOk = bmiInit();
  Serial.println(imuOk ? "BMI160 found" : "BMI160 NOT found: check SDA->A4, SCL->A5, VIN->3.3V, GND");
  Serial.println("Plug in battery, wait for ESC beeps, then type a throttle.");
  Serial.println("ms,throttle_us,height_cm,accZ_g,gyroX_dps,gyroY_dps,gyroZ_dps");
}

void loop() {
  if (Serial.available()) {
    String in = Serial.readStringUntil('\n'); in.trim();
    if (in == "s" || in == "0") throttle = MIN_US;
    else if (in.length()) throttle = constrain(in.toInt(), MIN_US, MAX_US);
  }
  esc.writeMicroseconds(throttle);

  float gx = 0, gy = 0, gz = 0, az = 0;
  if (imuOk) bmiReadAll(gx, gy, gz, az);

  Serial.print(millis()); Serial.print(",");
  Serial.print(throttle); Serial.print(",");
  Serial.print(readDistanceCm()); Serial.print(",");
  Serial.print(az, 3); Serial.print(",");
  Serial.print(gx, 1); Serial.print(",");
  Serial.print(gy, 1); Serial.print(",");
  Serial.println(gz, 1);
  delay(50);
}
