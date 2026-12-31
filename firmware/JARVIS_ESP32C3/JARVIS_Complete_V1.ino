/*
  ============================================================
    JARVIS ESP32-C3 SUPER MINI - COMPLETE V1.0
    OLED + WIFI + 16 EXPRESSIONS + MPU6050 + TOUCH + AUDIO TEST
  ============================================================
  Board: ESP32-C3 Super Mini
  OLED SSD1306 128x64, I2C 0x3C, U8G2_R2
  OLED/MPU6050 I2C: SDA GPIO0, SCL GPIO3
  Battery sense: GPIO4
  MAX98357A: BCLK 7, LRC 5, DIN 6, SD 10
  INMP441: SCK 2, WS 1, SD 8
  TTP223 OUT: GPIO20
  MPU6050: 0x68
  Audio test: Send 'r' in Serial Monitor (115200 baud).
  WiFi passwords are placeholders. Fill locally; do not publish.
  ============================================================
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>
#include <driver/i2s.h>

// ---------------- PIN MAP ----------------
#define OLED_SDA 0
#define OLED_SCL 3
#define BATTERY_PIN 4
#define MIC_BCLK 2
#define MIC_WS 1
#define MIC_DIN 8
#define SPK_BCLK 7
#define SPK_LRC 5
#define SPK_DOUT 6
#define AMP_SD 10
#define TOUCH_PIN 20
#define MPU_ADDR 0x68

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R2, U8X8_PIN_NONE);

// ---------------- WIFI ----------------
const char* wifiNames[] = {"ovro", "vivo_y17s", "redmi14c"};
const char* wifiPasswords[] = {
  "YOUR_OVRO_PASSWORD",
  "YOUR_VIVO_Y17S_PASSWORD",
  "YOUR_REDMI14C_PASSWORD"
};
const int WIFI_COUNT = 3;
int currentWiFi = -1, connectingWiFi = -1, nextWiFi = 0;
bool wifiConnecting = false, internetOK = false;
int internetFailCount = 0;
uint32_t wifiAttemptStarted = 0, nextWifiRetry = 0, lastInternetCheck = 0;
const uint32_t WIFI_CONNECT_TIMEOUT = 12000;
const uint32_t WIFI_RETRY_DELAY = 1500;
const uint32_t INTERNET_CHECK_INTERVAL = 30000;

void startWiFiAttempt(int index) {
  if (index < 0 || index >= WIFI_COUNT) return;
  Serial.print("Trying WiFi: "); Serial.println(wifiNames[index]);
  WiFi.disconnect(false, false);
  connectingWiFi = index;
  nextWiFi = (index + 1) % WIFI_COUNT;
  wifiConnecting = true;
  internetOK = false;
  internetFailCount = 0;
  wifiAttemptStarted = millis();
  WiFi.begin(wifiNames[index], wifiPasswords[index]);
}

void maintainWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    if (wifiConnecting) {
      currentWiFi = connectingWiFi;
      wifiConnecting = false;
      lastInternetCheck = millis() - INTERNET_CHECK_INTERVAL;
      Serial.print("WiFi connected: "); Serial.println(WiFi.SSID());
      Serial.print("IP: "); Serial.println(WiFi.localIP());
    }
    return;
  }
  if (wifiConnecting) {
    if (millis() - wifiAttemptStarted >= WIFI_CONNECT_TIMEOUT) {
      Serial.println("WiFi timeout");
      wifiConnecting = false;
      WiFi.disconnect(false, false);
      nextWifiRetry = millis() + WIFI_RETRY_DELAY;
    }
    return;
  }
  if (millis() < nextWifiRetry) return;
  nextWifiRetry = millis() + WIFI_RETRY_DELAY;
  startWiFiAttempt(nextWiFi);
}

bool checkInternet() {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClient client;
  client.setTimeout(2000);
  bool ok = client.connect(IPAddress(1, 1, 1, 1), 443);
  client.stop();
  return ok;
}

void maintainInternet() {
  if (WiFi.status() != WL_CONNECTED) { internetOK = false; return; }
  if (millis() - lastInternetCheck < INTERNET_CHECK_INTERVAL) return;
  lastInternetCheck = millis();
  internetOK = checkInternet();
  if (internetOK) {
    internetFailCount = 0;
    Serial.println("Internet reachable");
  } else {
    internetFailCount++;
    Serial.printf("Internet check failed: %d\n", internetFailCount);
    if (internetFailCount >= 3) {
      internetFailCount = 0;
      wifiConnecting = false;
      WiFi.disconnect(false, false);
      nextWiFi = (currentWiFi + 1 + WIFI_COUNT) % WIFI_COUNT;
      currentWiFi = -1;
      nextWifiRetry = millis() + WIFI_RETRY_DELAY;
    }
  }
}

// ---------------- BATTERY ----------------
float batteryVoltage = 0;
int batteryPercent = 0;

void readBattery() {
  uint32_t total = 0;
  for (int i = 0; i < 8; i++) {
    total += analogRead(BATTERY_PIN);
    delay(2);
  }
  float raw = total / 8.0f;
  batteryVoltage = (raw / 4095.0f) * 3.3f * 2.0f;
  if (batteryVoltage >= 4.20f) batteryPercent = 100;
  else if (batteryVoltage <= 3.30f) batteryPercent = 0;
  else batteryPercent = (int)((batteryVoltage - 3.30f) / 0.90f * 100.0f);
  batteryPercent = constrain(batteryPercent, 0, 100);
}

// ---------------- MPU6050 ----------------
float ax = 0, ay = 0, az = 1, gx = 0, gy = 0, gz = 0;
float smoothRoll = 0, smoothPitch = 0, lastMagnitude = 1;
int eyeOffsetX = 0, eyeOffsetY = 0;
bool mpuOK = false;
uint32_t dizzyUntil = 0, lastMotionMs = 0;

bool writeMPU(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg); Wire.write(value);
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
  Wire.read(); Wire.read();
  int16_t rgx = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t rgy = (int16_t)((Wire.read() << 8) | Wire.read());
  int16_t rgz = (int16_t)((Wire.read() << 8) | Wire.read());
  ax = rax / 16384.0f; ay = ray / 16384.0f; az = raz / 16384.0f;
  gx = rgx / 131.0f; gy = rgy / 131.0f; gz = rgz / 131.0f;
  return true;
}

bool setupMPU() {
  if (!writeMPU(0x6B, 0x00)) return false;
  delay(100);
  return writeMPU(0x1C, 0x00) && writeMPU(0x1B, 0x00);
}

// ---------------- EXPRESSIONS ----------------
enum FaceMode : uint8_t {
  HAPPY, BLINK, LOOK_RIGHT, LOOK_LEFT, LOOK_UP, LOOK_DOWN,
  LISTENING, THINKING, SPEAKING, SLEEPING, ANGRY, CRYING,
  DIZZY, SURPRISED, WINK, LOVE
};
FaceMode faceMode = HAPPY;
bool touchLatched = false;
bool lastTouchReading = false, stableTouchState = false;
uint32_t touchDebounceTimer = 0;
uint32_t lastBlinkMs = 0;
uint32_t lastSensorMs = 0, lastDrawMs = 0, lastBatteryMs = 0;
const uint32_t TOUCH_DEBOUNCE = 50;

void eyeBox(int x, int y, int w, int h, int radius = 6) {
  oled.drawRBox(x, y, w, h, radius);
}
void drawEyes(int dx, int dy, int w = 20, int h = 25) {
  eyeBox(31 + dx, 13 + dy, w, h);
  eyeBox(77 + dx, 13 + dy, w, h);
}
void drawSmile(int y = 43) {
  oled.drawLine(57, y, 60, y + 3);
  oled.drawLine(60, y + 3, 64, y + 4);
  oled.drawLine(64, y + 4, 68, y + 3);
  oled.drawLine(68, y + 3, 71, y);
}
void drawBatteryAndWiFi() {
  oled.drawFrame(3, 54, 15, 8); oled.drawBox(18, 56, 2, 4);
  int bars = batteryPercent > 70 ? 3 : batteryPercent > 35 ? 2 : batteryPercent > 5 ? 1 : 0;
  for (int i = 0; i < bars; i++) oled.drawBox(5 + i * 4, 56, 3, 4);
  int signalBars = 0;
  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI();
    signalBars = rssi > -60 ? 3 : rssi > -75 ? 2 : 1;
  }
  for (int i = 0; i < 3; i++) {
    int x = 110 + i * 6, h = 3 + i * 3, y = 62 - h;
    if (i < signalBars) oled.drawBox(x, y, 3, h);
    else oled.drawFrame(x, y, 3, h);
  }
  // Tiny dot indicates external connectivity check, not merely WiFi association.
  if (internetOK) oled.drawDisc(106, 60, 1);
}

void drawFace(FaceMode mode) {
  oled.clearBuffer();
  int x = eyeOffsetX, y = eyeOffsetY;
  switch (mode) {
    case HAPPY: drawEyes(x,y); drawSmile(); break;
    case BLINK:
      oled.drawRBox(30+x,25+y,23,5,2); oled.drawRBox(75+x,25+y,23,5,2); drawSmile(); break;
    case LOOK_RIGHT:
      eyeBox(37+x,14+y,20,24); eyeBox(83+x,14+y,20,24); drawSmile(); break;
    case LOOK_LEFT:
      eyeBox(25+x,14+y,20,24); eyeBox(71+x,14+y,20,24); drawSmile(); break;
    case LOOK_UP:
      eyeBox(31+x,9+y,20,24); eyeBox(77+x,9+y,20,24); drawSmile(); break;
    case LOOK_DOWN:
      eyeBox(31+x,19+y,20,24); eyeBox(77+x,19+y,20,24); drawSmile(); break;
    case LISTENING:
      eyeBox(28+x,12+y,25,27); eyeBox(75+x,12+y,25,27); oled.drawDisc(64,47,3); break;
    case THINKING:
      oled.drawRBox(29+x,18+y,23,6,3); eyeBox(77+x,12+y,20,26);
      oled.drawDisc(65,47,2); oled.drawDisc(75,42,2); break;
    case SPEAKING:
      drawEyes(x,y); oled.drawEllipse(64,47,7,5); break;
    case SLEEPING:
      oled.drawLine(30+x,31+y,52+x,31+y); oled.drawLine(76+x,31+y,98+x,31+y);
      oled.drawCircle(64,48,3); oled.setFont(u8g2_font_5x7_tf);
      oled.drawStr(105,19,"Z"); oled.drawStr(113,12,"Z"); break;
    case ANGRY:
      eyeBox(31+x,20+y,20,20); eyeBox(77+x,20+y,20,20);
      oled.drawLine(27,13,53,21); oled.drawLine(101,21,127,13);
      oled.drawLine(57,49,71,49); break;
    case CRYING:
      eyeBox(31+x,13+y,20,22); eyeBox(77+x,13+y,20,22);
      oled.drawLine(40,37,37,48); oled.drawLine(86,37,89,48);
      oled.drawLine(57,49,71,49); break;
    case DIZZY:
      oled.drawCircle(41,27,12); oled.drawCircle(87,27,12);
      oled.drawLine(35,21,47,33); oled.drawLine(47,21,35,33);
      oled.drawLine(81,21,93,33); oled.drawLine(93,21,81,33);
      oled.drawLine(57,48,71,48); break;
    case SURPRISED:
      oled.drawCircle(41,26,12); oled.drawCircle(87,26,12); oled.drawCircle(64,48,5); break;
    case WINK:
      eyeBox(31+x,14+y,20,24); oled.drawLine(76,26,99,26); drawSmile(); break;
    case LOVE:
      oled.drawCircle(41,26,11); oled.drawCircle(87,26,11);
      oled.drawLine(30,26,41,39); oled.drawLine(52,26,41,39);
      oled.drawLine(76,26,87,39); oled.drawLine(98,26,87,39); drawSmile(); break;
  }
  drawBatteryAndWiFi();
  oled.sendBuffer();
}

void updateMotion() {
  if (!readMPU()) { mpuOK = false; return; }
  mpuOK = true;
  float roll = atan2f(ay, az) * 57.2958f;
  float pitch = atan2f(-ax, sqrtf(ay*ay + az*az)) * 57.2958f;
  smoothRoll = smoothRoll * 0.82f + roll * 0.18f;
  smoothPitch = smoothPitch * 0.82f + pitch * 0.18f;
  float magnitude = sqrtf(ax*ax + ay*ay + az*az);
  bool shake = fabsf(magnitude-lastMagnitude) > 0.38f ||
               fabsf(gx)>210 || fabsf(gy)>210 || fabsf(gz)>210;
  lastMagnitude = magnitude;
  if (shake) { dizzyUntil = millis()+1800; lastMotionMs = millis(); }
  if (millis() < dizzyUntil) {
    faceMode = DIZZY;
    eyeOffsetX = ((millis()/90)&1) ? 7 : -7;
    eyeOffsetY = ((millis()/110)&1) ? 4 : -4;
    return;
  }
  eyeOffsetX = constrain((int)(smoothRoll/3.0f), -8, 8);
  eyeOffsetY = constrain((int)(smoothPitch/3.0f), -6, 6);
  const float deadZone = 13.0f;
  if (smoothRoll > deadZone) faceMode = LOOK_RIGHT;
  else if (smoothRoll < -deadZone) faceMode = LOOK_LEFT;
  else if (smoothPitch > deadZone) faceMode = LOOK_DOWN;
  else if (smoothPitch < -deadZone) faceMode = LOOK_UP;
  else faceMode = touchLatched ? LISTENING : HAPPY;
  if (fabsf(smoothRoll)>deadZone || fabsf(smoothPitch)>deadZone) lastMotionMs = millis();
  if (!touchLatched && fabsf(smoothRoll)<7 && fabsf(smoothPitch)<7 &&
      millis()-lastMotionMs>15000) faceMode = SLEEPING;
}

void checkTouch() {
  bool reading = digitalRead(TOUCH_PIN);
  if (reading != lastTouchReading) touchDebounceTimer = millis();
  if (millis()-touchDebounceTimer > TOUCH_DEBOUNCE && reading != stableTouchState) {
    stableTouchState = reading;
    if (stableTouchState) {
      touchLatched = !touchLatched;
      faceMode = touchLatched ? LISTENING : HAPPY;
      Serial.println(touchLatched ? "Touch: LISTENING" : "Touch: IDLE");
    }
  }
  lastTouchReading = reading;
}

// ---------------- AUDIO TEST (SERIAL 'r') ----------------
#define SAMPLE_RATE 16000
#define RECORD_SECONDS 5
#define RECORD_SAMPLES (SAMPLE_RATE * RECORD_SECONDS)
#define SKIP_SAMPLES (SAMPLE_RATE / 4)
#define PLAY_SAMPLES (RECORD_SAMPLES - SKIP_SAMPLES)
#define MIC_BUFFER_SIZE 256
#define VOICE_GAIN 11.0f
#define FADE_IN_SAMPLES (SAMPLE_RATE * 15 / 1000)
#define FADE_OUT_SAMPLES (SAMPLE_RATE * 20 / 1000)

int16_t recordedAudio[RECORD_SAMPLES];
int32_t micBuffer[MIC_BUFFER_SIZE];
int16_t speakerBuffer[MIC_BUFFER_SIZE * 2];
bool i2sInstalled = false;
bool audioBusy = false;

void stopI2S() {
  if (i2sInstalled) { i2s_driver_uninstall(I2S_NUM_0); i2sInstalled = false; }
  digitalWrite(AMP_SD, LOW);
}
bool startMicrophone() {
  stopI2S();
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = SAMPLE_RATE;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = 0; c.dma_buf_count = 8; c.dma_buf_len = MIC_BUFFER_SIZE;
  c.use_apll = false; c.tx_desc_auto_clear = false; c.fixed_mclk = 0;
  if (i2s_driver_install(I2S_NUM_0,&c,0,NULL) != ESP_OK) return false;
  i2sInstalled = true;
  i2s_pin_config_t p = {};
  p.bck_io_num = MIC_BCLK; p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE; p.data_in_num = MIC_DIN;
  if (i2s_set_pin(I2S_NUM_0,&p) != ESP_OK) { stopI2S(); return false; }
  i2s_zero_dma_buffer(I2S_NUM_0);
  return true;
}
bool recordAudio() {
  if (!startMicrophone()) { Serial.println("MIC I2S start failed"); return false; }
  Serial.println("Recording 5 seconds...");
  size_t bytesRead = 0;
  int total = 0;
  while (total < RECORD_SAMPLES) {
    if (i2s_read(I2S_NUM_0,micBuffer,sizeof(micBuffer),&bytesRead,portMAX_DELAY) != ESP_OK || !bytesRead) continue;
    int count = bytesRead / sizeof(int32_t);
    for (int i=0; i<count && total<RECORD_SAMPLES; i++) {
      int32_t v = micBuffer[i] >> 14;
      if (v > 32767) v = 32767;
      if (v < -32768) v = -32768;
      recordedAudio[total++] = (int16_t)v;
    }
  }
  Serial.println("Recording complete");
  return true;
}
bool startSpeaker() {
  stopI2S();
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  c.sample_rate = SAMPLE_RATE;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = 0; c.dma_buf_count = 8; c.dma_buf_len = 128;
  c.use_apll = false; c.tx_desc_auto_clear = true; c.fixed_mclk = 0;
  if (i2s_driver_install(I2S_NUM_0,&c,0,NULL) != ESP_OK) return false;
  i2sInstalled = true;
  i2s_pin_config_t p = {};
  p.bck_io_num = SPK_BCLK; p.ws_io_num = SPK_LRC;
  p.data_out_num = SPK_DOUT; p.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_NUM_0,&p) != ESP_OK) { stopI2S(); return false; }
  i2s_zero_dma_buffer(I2S_NUM_0);
  digitalWrite(AMP_SD,HIGH);
  return true;
}
void playRecordedAudio() {
  size_t written = 0;
  int pos = 0;
  while (pos < PLAY_SAMPLES) {
    int count = min(MIC_BUFFER_SIZE, PLAY_SAMPLES-pos);
    for (int i=0; i<count; i++) {
      int idx = SKIP_SAMPLES + pos + i;
      float fade = 1.0f;
      if (i+pos < FADE_IN_SAMPLES) fade = (float)(i+pos)/FADE_IN_SAMPLES;
      int fadeOutStart = PLAY_SAMPLES-FADE_OUT_SAMPLES;
      if (i+pos >= fadeOutStart) {
        float f = (float)(PLAY_SAMPLES-1-(i+pos))/FADE_OUT_SAMPLES;
        if (f < fade) fade = f;
      }
      float v = recordedAudio[idx] * fade * VOICE_GAIN;
      if (v > 32767) v = 32767;
      if (v < -32768) v = -32768;
      speakerBuffer[i*2] = (int16_t)v;
      speakerBuffer[i*2+1] = (int16_t)v;
    }
    i2s_write(I2S_NUM_0,speakerBuffer,count*2*sizeof(int16_t),&written,portMAX_DELAY);
    pos += count;
  }
}
void runAudioTest() {
  if (audioBusy) return;
  audioBusy = true;
  faceMode = LISTENING;
  Serial.println("Audio test started; display/WiFi updates pause during recording/playback.");
  bool ok = recordAudio();
  stopI2S();
  if (ok && startSpeaker()) {
    faceMode = SPEAKING;
    Serial.println("Playing last 4.75 seconds; first 0.25 seconds skipped.");
    playRecordedAudio();
  } else {
    Serial.println("Audio test failed.");
  }
  stopI2S();
  faceMode = touchLatched ? LISTENING : HAPPY;
  audioBusy = false;
  Serial.println("Audio test finished.");
}

// ---------------- SETUP / LOOP ----------------
void setup() {
  Serial.begin(115200);
  delay(800);
  Serial.println("\nJARVIS COMPLETE V1.0 booting");
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
  pinMode(AMP_SD, OUTPUT);
  digitalWrite(AMP_SD, LOW);
  analogReadResolution(12);

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  oled.begin();

  if (setupMPU()) {
    mpuOK = true;
    readMPU();
    lastMagnitude = sqrtf(ax*ax+ay*ay+az*az);
    Serial.println("MPU6050 ready");
  } else {
    mpuOK = false;
    Serial.println("WARNING: MPU6050 not detected; face and other functions continue.");
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  startWiFiAttempt(0);

  readBattery();
  lastMotionMs = millis();
  lastBlinkMs = millis();
  drawFace(HAPPY);
  Serial.println("Ready. Send 'r' in Serial Monitor to run 5s record + 4.75s playback.");
}

void loop() {
  if (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == 'r' || ch == 'R') runAudioTest();
    if (ch == 'h' || ch == 'H') { faceMode = HAPPY; touchLatched = false; }
    if (ch == 'l' || ch == 'L') { faceMode = LISTENING; touchLatched = true; }
  }

  maintainWiFi();
  maintainInternet();
  checkTouch();

  uint32_t now = millis();
  if (now-lastSensorMs >= 25) {
    lastSensorMs = now;
    if (mpuOK) updateMotion();
  }
  if (now-lastBatteryMs >= 2000) {
    lastBatteryMs = now;
    readBattery();
  }

  if (faceMode == HAPPY && now-lastBlinkMs > 5000) {
    faceMode = BLINK;
    lastBlinkMs = now;
  } else if (faceMode == BLINK && now-lastBlinkMs > 160) {
    faceMode = touchLatched ? LISTENING : HAPPY;
  }

  if (now-lastDrawMs >= 70) {
    lastDrawMs = now;
    drawFace(faceMode);
  }
  delay(5);
}
