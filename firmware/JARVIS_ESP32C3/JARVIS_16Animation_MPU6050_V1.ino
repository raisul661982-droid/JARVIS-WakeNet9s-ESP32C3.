/*
  ============================================================
    JARVIS ESP32-C3 SUPER MINI
    16 OLED EXPRESSIONS + MPU6050 MOTION DEMO V1.0
  ============================================================

  OLED SSD1306 128x64 I2C 0x3C:
    SDA GPIO0, SCL GPIO3, U8G2_R2 rotation

  MPU6050 (same I2C bus):
    SDA GPIO0, SCL GPIO3, VCC 3.3V, GND GND, AD0 GND (0x68)

  Other project pins are intentionally not initialized here:
    INMP441: SCK 2, WS 1, SD 8
    MAX98357A: BCLK 7, LRC 5, DIN 6, SD 10
    TTP223 OUT: GPIO20
    Future servo: GPIO21

  Motion:
    Tilt left/right and forward/back to move the eyes.
    A quick shake triggers the dizzy expression.
    16 expression styles are included as a standalone demo.
  ============================================================
*/

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>

#define I2C_SDA       0
#define I2C_SCL       3
#define MPU_ADDR      0x68

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R2, U8X8_PIN_NONE);

enum FaceMode : uint8_t {
  HAPPY, BLINK, LOOK_RIGHT, LOOK_LEFT, LOOK_UP, LOOK_DOWN,
  LISTENING, THINKING, SPEAKING, SLEEPING, ANGRY, CRYING,
  DIZZY, SURPRISED, WINK, LOVE
};

FaceMode faceMode = HAPPY;

float ax = 0, ay = 0, az = 1;
float gx = 0, gy = 0, gz = 0;
float rollDeg = 0, pitchDeg = 0;
float smoothRoll = 0, smoothPitch = 0;
float lastMagnitude = 1.0f;

int eyeOffsetX = 0;
int eyeOffsetY = 0;

uint32_t lastSensorMs = 0;
uint32_t lastDrawMs = 0;
uint32_t lastMotionMs = 0;
uint32_t dizzyUntil = 0;
uint32_t lastBlinkMs = 0;
uint8_t idleExpression = 0;
bool mpuOK = false;

bool writeMPU(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)14) != 14) return false;

  int16_t rax = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t ray = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t raz = (int16_t)((Wire.read() << 8) | Wire.read());
  Wire.read(); Wire.read(); // temperature
  int16_t rgx = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t rgy = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t rgz = (int16_t)((Wire.read() << 8) | Wire.read());

  ax = rax / 16384.0f;
  ay = ray / 16384.0f;
  az = raz / 16384.0f;
  gx = rgx / 131.0f;
  gy = rgy / 131.0f;
  gz = rgz / 131.0f;
  return true;
}

bool setupMPU() {
  if (!writeMPU(0x6B, 0x00)) return false; // wake
  delay(100);
  if (!writeMPU(0x1C, 0x00)) return false; // +/-2g
  if (!writeMPU(0x1B, 0x00)) return false; // +/-250 dps
  return true;
}

void drawBatteryAndSignal() {
  // Small battery icon, bottom-left (illustrative only; no voltage reading)
  u8g2.drawFrame(3, 54, 15, 8);
  u8g2.drawBox(18, 56, 2, 4);
  u8g2.drawBox(5, 56, 3, 4);
  u8g2.drawBox(9, 56, 3, 4);
  // Small Wi-Fi strength bars, bottom-right (illustrative only)
  u8g2.drawBox(110, 59, 3, 3);
  u8g2.drawBox(116, 56, 3, 6);
  u8g2.drawBox(122, 52, 3, 10);
}

void eyeBox(int x, int y, int w, int h, int radius = 7) {
  u8g2.drawRBox(x, y, w, h, radius);
}

void drawSmile(int y = 43) {
  u8g2.drawLine(57, y, 60, y + 3);
  u8g2.drawLine(60, y + 3, 64, y + 4);
  u8g2.drawLine(64, y + 4, 68, y + 3);
  u8g2.drawLine(68, y + 3, 71, y);
}

void drawEyes(int xShift, int yShift, int w = 20, int h = 25) {
  eyeBox(31 + xShift, 13 + yShift, w, h);
  eyeBox(77 + xShift, 13 + yShift, w, h);
}

void drawFace(FaceMode mode) {
  u8g2.clearBuffer();

  int x = eyeOffsetX;
  int y = eyeOffsetY;
  switch (mode) {
    case HAPPY:
      drawEyes(x, y); drawSmile(43); break;

    case BLINK:
      u8g2.drawRBox(30 + x, 25 + y, 23, 5, 2);
      u8g2.drawRBox(75 + x, 25 + y, 23, 5, 2);
      drawSmile(43); break;

    case LOOK_RIGHT:
      eyeBox(31 + x + 6, 14 + y, 20, 24);
      eyeBox(77 + x + 6, 14 + y, 20, 24);
      drawSmile(43); break;

    case LOOK_LEFT:
      eyeBox(31 + x - 6, 14 + y, 20, 24);
      eyeBox(77 + x - 6, 14 + y, 20, 24);
      drawSmile(43); break;

    case LOOK_UP:
      eyeBox(31 + x, 9 + y, 20, 24);
      eyeBox(77 + x, 9 + y, 20, 24);
      drawSmile(43); break;

    case LOOK_DOWN:
      eyeBox(31 + x, 19 + y, 20, 24);
      eyeBox(77 + x, 19 + y, 20, 24);
      drawSmile(43); break;

    case LISTENING:
      eyeBox(28 + x, 12 + y, 25, 27);
      eyeBox(75 + x, 12 + y, 25, 27);
      u8g2.drawDisc(64, 47, 3); break;

    case THINKING:
      u8g2.drawRBox(29 + x, 18 + y, 23, 6, 3);
      eyeBox(77 + x, 12 + y, 20, 26);
      u8g2.drawDisc(65, 47, 2);
      u8g2.drawDisc(75, 42, 2); break;

    case SPEAKING:
      drawEyes(x, y);
      u8g2.drawEllipse(64, 47, 7, 5); break;

    case SLEEPING:
      u8g2.drawArc(41 + x, 31 + y, 12, 7, 180, 360);
      u8g2.drawArc(87 + x, 31 + y, 12, 7, 180, 360);
      u8g2.drawCircle(64, 48, 3);
      u8g2.setFont(u8g2_font_5x7_tf);
      u8g2.drawStr(105, 19, "Z"); u8g2.drawStr(113, 12, "Z"); break;

    case ANGRY:
      eyeBox(31 + x, 20 + y, 20, 20);
      eyeBox(77 + x, 20 + y, 20, 20);
      u8g2.drawLine(27, 13, 53, 21);
      u8g2.drawLine(101, 21, 127, 13);
      u8g2.drawLine(57, 49, 71, 49); break;

    case CRYING:
      eyeBox(31 + x, 13 + y, 20, 22);
      eyeBox(77 + x, 13 + y, 20, 22);
      u8g2.drawLine(40, 37, 37, 48); u8g2.drawLine(86, 37, 89, 48);
      u8g2.drawArc(64, 49, 7, 4, 180, 360); break;

    case DIZZY:
      u8g2.drawCircle(41, 27, 12); u8g2.drawCircle(87, 27, 12);
      u8g2.drawLine(41, 27, 48, 20); u8g2.drawLine(87, 27, 94, 20);
      u8g2.drawLine(57, 48, 71, 48);
      u8g2.drawLine(57, 44, 71, 52); break;

    case SURPRISED:
      u8g2.drawCircle(41, 26, 12); u8g2.drawCircle(87, 26, 12);
      u8g2.drawCircle(64, 48, 5); break;

    case WINK:
      eyeBox(31 + x, 14 + y, 20, 24);
      u8g2.drawLine(76, 26, 99, 26);
      drawSmile(43); break;

    case LOVE:
      u8g2.drawCircle(41, 26, 11); u8g2.drawCircle(87, 26, 11);
      u8g2.drawLine(30, 26, 41, 39); u8g2.drawLine(52, 26, 41, 39);
      u8g2.drawLine(76, 26, 87, 39); u8g2.drawLine(98, 26, 87, 39);
      drawSmile(43); break;
  }

  drawBatteryAndSignal();
  u8g2.sendBuffer();
}

void updateMotion() {
  if (!readMPU()) {
    mpuOK = false;
    return;
  }
  mpuOK = true;

  rollDeg = atan2f(ay, az) * 57.2958f;
  pitchDeg = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.2958f;

  smoothRoll = smoothRoll * 0.82f + rollDeg * 0.18f;
  smoothPitch = smoothPitch * 0.82f + pitchDeg * 0.18f;

  float magnitude = sqrtf(ax * ax + ay * ay + az * az);
  bool shake = fabsf(magnitude - lastMagnitude) > 0.38f ||
               fabsf(gx) > 210 || fabsf(gy) > 210 || fabsf(gz) > 210;
  lastMagnitude = magnitude;

  if (shake) {
    dizzyUntil = millis() + 1800;
    lastMotionMs = millis();
  }

  if (millis() < dizzyUntil) {
    faceMode = DIZZY;
    eyeOffsetX = ((millis() / 90) & 1) ? 7 : -7;
    eyeOffsetY = ((millis() / 110) & 1) ? 4 : -4;
    return;
  }

  eyeOffsetX = constrain((int)(smoothRoll / 3.0f), -8, 8);
  eyeOffsetY = constrain((int)(smoothPitch / 3.0f), -6, 6);

  const float deadZone = 13.0f;
  if (smoothRoll > deadZone) faceMode = LOOK_RIGHT;
  else if (smoothRoll < -deadZone) faceMode = LOOK_LEFT;
  else if (smoothPitch > deadZone) faceMode = LOOK_DOWN;
  else if (smoothPitch < -deadZone) faceMode = LOOK_UP;
  else faceMode = HAPPY;

  if (fabsf(smoothRoll) > deadZone || fabsf(smoothPitch) > deadZone) {
    lastMotionMs = millis();
  }

  if (fabsf(smoothRoll) < 7 && fabsf(smoothPitch) < 7 &&
      millis() - lastMotionMs > 15000) {
    faceMode = SLEEPING;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  u8g2.begin();

  if (!setupMPU()) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tf);
    u8g2.drawStr(12, 28, "MPU6050 ERROR");
    u8g2.drawStr(12, 44, "Check I2C wiring");
    u8g2.sendBuffer();
    Serial.println("MPU6050 not found at 0x68");
    while (true) delay(1000);
  }

  readMPU();
  lastMagnitude = sqrtf(ax * ax + ay * ay + az * az);
  lastMotionMs = millis();
  lastBlinkMs = millis();
  Serial.println("JARVIS 16-expression MPU6050 demo ready");
}

void loop() {
  uint32_t now = millis();

  if (now - lastSensorMs >= 25) {
    lastSensorMs = now;
    updateMotion();
  }

  // Occasional blink while level and awake
  if (faceMode == HAPPY && now - lastBlinkMs > 5000) {
    faceMode = BLINK;
    lastBlinkMs = now;
  } else if (faceMode == BLINK && now - lastBlinkMs > 160) {
    faceMode = HAPPY;
  }

  if (now - lastDrawMs >= 70) {
    lastDrawMs = now;
    drawFace(faceMode);
  }

  static uint32_t lastLog = 0;
  if (now - lastLog >= 500) {
    lastLog = now;
    Serial.print("Roll="); Serial.print(smoothRoll, 1);
    Serial.print(" Pitch="); Serial.print(smoothPitch, 1);
    Serial.print(" Mode="); Serial.println((int)faceMode);
  }
}
