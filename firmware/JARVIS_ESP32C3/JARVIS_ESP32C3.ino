/*
  ==========================================
       JARVIS ESP32-C3 SUPER MINI
       OLED ROBOT FACE V5
       STABLE WIFI + AUTO FAILOVER
  ==========================================

  Board: ESP32-C3 Super Mini
  Arduino ESP32 Core: 2.x

  OLED: SDA 0 / SCL 3
  Battery: GPIO 4
  Touch: GPIO 10
  INMP441: SCK 2 / WS 1 / SD 8
  MAX98357A: BCLK 7 / LRC 5 / DIN 6

  Features:
  Robot Eyes, 7 Emotions, Touch,
  Battery, WiFi Signal, Three WiFi Networks,
  Automatic Reconnect, Internet Check

  IMPORTANT:
  Replace the three WiFi password placeholders below
  with your own credentials locally. Do not commit real
  WiFi passwords to this public repository.
*/

// ==========================================
// LIBRARIES
// ==========================================

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFiClient.h>

// ==========================================
// OLED
// ==========================================

#define OLED_SDA 0
#define OLED_SCL 3

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(
  U8G2_R2,
  U8X8_PIN_NONE
);

// ==========================================
// EYES
// ==========================================

const int eyeW = 22;
const int eyeH = 26;
const int eyeY = 0;
const int eyeGap = 22;

const int leftEyeX = 31;
const int rightEyeX = leftEyeX + eyeW + eyeGap;

// ==========================================
// TOUCH
// ==========================================

#define TOUCH_PIN 10

bool touchState = false;
bool lastTouchReading = LOW;
bool stableTouchState = LOW;

unsigned long touchDebounceTimer = 0;

const unsigned long TOUCH_DEBOUNCE = 50;

// ==========================================
// BATTERY
// ==========================================

#define BATTERY_PIN 4

float batteryVoltage = 0.0;
int batteryPercent = 0;

// ==========================================
// WIFI SETTINGS
// ==========================================

// Add the real passwords locally before uploading firmware.
// Keep credentials out of this public GitHub repository.

const char* wifiNames[] = {
  "ovro",
  "vivo_y17s",
  "redmi14c"
};

const char* wifiPasswords[] = {
  "YOUR_OVRO_PASSWORD",
  "YOUR_VIVO_Y17S_PASSWORD",
  "YOUR_REDMI14C_PASSWORD"
};

const int WIFI_COUNT = 3;

// WiFi state

int currentWiFi = -1;
int connectingWiFi = -1;
int nextWiFi = 0;

bool wifiConnecting = false;
bool internetOK = false;

int internetFailCount = 0;

unsigned long wifiAttemptStarted = 0;
unsigned long nextWifiRetry = 0;
unsigned long lastInternetCheck = 0;

unsigned long batteryTimer = 0;
unsigned long displayTimer = 0;

const unsigned long WIFI_CONNECT_TIMEOUT = 12000;
const unsigned long WIFI_RETRY_DELAY = 1500;
const unsigned long INTERNET_CHECK_INTERVAL = 30000;

// ==========================================
// EMOTIONS
// ==========================================

enum JarvisMood {
  HAPPY,
  LISTENING,
  THINKING,
  SLEEPING,
  ANGRY,
  CRYING,
  DIZZY
};

JarvisMood mood = HAPPY;

// ==========================================
// WIFI CONNECTION START
// ==========================================

void startWiFiAttempt(int index) {

  if (index < 0 || index >= WIFI_COUNT) {
    return;
  }

  Serial.println();
  Serial.println("==========================");

  Serial.print("Trying WiFi: ");
  Serial.println(wifiNames[index]);

  WiFi.disconnect(false, false);

  connectingWiFi = index;
  nextWiFi = (index + 1) % WIFI_COUNT;

  wifiConnecting = true;

  internetOK = false;
  internetFailCount = 0;

  wifiAttemptStarted = millis();

  WiFi.begin(
    wifiNames[index],
    wifiPasswords[index]
  );
}

// ==========================================
// WIFI MAINTENANCE
// ==========================================

void maintainWiFi() {

  if (WiFi.status() == WL_CONNECTED) {

    if (wifiConnecting) {

      currentWiFi = connectingWiFi;

      wifiConnecting = false;

      internetOK = false;
      internetFailCount = 0;

      lastInternetCheck = millis() -
                          INTERNET_CHECK_INTERVAL;

      Serial.println();
      Serial.println("WIFI CONNECTED!");

      Serial.print("Network: ");
      Serial.println(WiFi.SSID());

      Serial.print("IP: ");
      Serial.println(WiFi.localIP());

      Serial.print("RSSI: ");
      Serial.println(WiFi.RSSI());

      Serial.println("==========================");
    }

    return;
  }

  // Detect connection loss

  if (wifiConnecting) {

    if (millis() - wifiAttemptStarted >=
        WIFI_CONNECT_TIMEOUT) {

      Serial.println("WiFi connection timeout!");

      wifiConnecting = false;

      WiFi.disconnect(false, false);

      nextWifiRetry = millis() + WIFI_RETRY_DELAY;
    }

    return;
  }

  // Retry saved networks

  if (millis() < nextWifiRetry) {
    return;
  }

  nextWifiRetry = millis() + WIFI_RETRY_DELAY;

  Serial.println("WiFi reconnecting...");

  startWiFiAttempt(nextWiFi);
}

// ==========================================
// INTERNET CONNECTION CHECK
// ==========================================

bool checkInternet() {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  WiFiClient client;

  client.setTimeout(2000);

  // Test external internet connectivity

  bool connected = client.connect(
    IPAddress(1, 1, 1, 1),
    443
  );

  client.stop();

  return connected;
}

// ==========================================
// INTERNET MONITOR
// ==========================================

void maintainInternet() {

  if (WiFi.status() != WL_CONNECTED) {
    internetOK = false;
    return;
  }

  if (millis() - lastInternetCheck <
      INTERNET_CHECK_INTERVAL) {
    return;
  }

  lastInternetCheck = millis();

  Serial.println("Checking Internet...");

  internetOK = checkInternet();

  if (internetOK) {

    internetFailCount = 0;

    Serial.println("INTERNET ONLINE");

  }
  else {

    internetFailCount++;

    Serial.print("INTERNET FAILED: ");
    Serial.println(internetFailCount);

    // Switch WiFi after 3 failures

    if (internetFailCount >= 3) {

      Serial.println("Switching WiFi network!");

      internetFailCount = 0;
      internetOK = false;

      wifiConnecting = false;

      WiFi.disconnect(false, false);

      nextWiFi = (currentWiFi + 1) % WIFI_COUNT;

      currentWiFi = -1;

      nextWifiRetry = millis() + WIFI_RETRY_DELAY;
    }
  }
}

// ==========================================
// BATTERY READING
// ==========================================

void readBattery() {

  uint32_t total = 0;

  for (int i = 0; i < 8; i++) {
    total += analogRead(BATTERY_PIN);
    delay(2);
  }

  float raw = total / 8.0;

  batteryVoltage =
    (raw / 4095.0) * 3.3 * 2.0;

  if (batteryVoltage >= 4.20) {
    batteryPercent = 100;
  }
  else if (batteryVoltage <= 3.30) {
    batteryPercent = 0;
  }
  else {
    batteryPercent =
      (int)((batteryVoltage - 3.30) / 0.90 * 100);
  }

  batteryPercent = constrain(
    batteryPercent, 0, 100
  );
}

// ==========================================
// ROBOT EYES
// ==========================================

void drawEyes() {

  switch (mood) {

    case HAPPY:
    case LISTENING:

      oled.drawRBox(leftEyeX, eyeY, eyeW, eyeH, 5);
      oled.drawRBox(rightEyeX, eyeY, eyeW, eyeH, 5);

      break;

    case THINKING:

      oled.drawRBox(leftEyeX, eyeY + 5, eyeW, eyeH - 5, 5);
      oled.drawRBox(rightEyeX, eyeY + 5, eyeW, eyeH - 5, 5);

      break;

    case SLEEPING:

      oled.drawLine(leftEyeX, 13, leftEyeX + eyeW, 13);
      oled.drawLine(rightEyeX, 13, rightEyeX + eyeW, 13);

      break;

    case ANGRY:

      oled.drawRBox(leftEyeX, eyeY + 5, eyeW, eyeH - 5, 4);
      oled.drawRBox(rightEyeX, eyeY + 5, eyeW, eyeH - 5, 4);

      oled.drawLine(30, 1, 53, 8);
      oled.drawLine(75, 8, 98, 1);

      break;

    case CRYING:

      oled.drawRBox(leftEyeX, eyeY, eyeW, eyeH, 5);
      oled.drawRBox(rightEyeX, eyeY, eyeW, eyeH, 5);

      oled.drawDisc(53, 31, 2);
      oled.drawDisc(75, 31, 2);

      break;

    case DIZZY:

      oled.drawCircle(42, 13, 10);
      oled.drawCircle(86, 13, 10);

      oled.drawLine(36, 7, 48, 19);
      oled.drawLine(48, 7, 36, 19);

      oled.drawLine(80, 7, 92, 19);
      oled.drawLine(92, 7, 80, 19);

      break;
  }

  // Nose

  oled.drawDisc(64, 36, 2);
}

// ==========================================
// BATTERY INDICATOR
// ==========================================

void drawBattery() {

  oled.drawFrame(2, 56, 15, 7);
  oled.drawBox(17, 58, 2, 3);

  int bars = 0;

  if (batteryPercent > 5) bars = 1;
  if (batteryPercent > 35) bars = 2;
  if (batteryPercent > 70) bars = 3;

  for (int i = 0; i < bars; i++) {

    oled.drawBox(
      4 + (i * 4),
      58,
      2,
      3
    );
  }
}

// ==========================================
// WIFI SIGNAL INDICATOR
// ==========================================

void drawWiFiBars() {

  int bars = 0;

  if (WiFi.status() == WL_CONNECTED) {

    int signal = WiFi.RSSI();

    bars = 1;

    if (signal > -75) bars = 2;
    if (signal > -60) bars = 3;
  }

  for (int i = 0; i < 3; i++) {

    int x = 112 + (i * 5);
    int h = 3 + (i * 2);
    int y = 63 - h;

    if (i < bars) {
      oled.drawBox(x, y, 3, h);
    }
    else {
      oled.drawFrame(x, y, 3, h);
    }
  }
}

// ==========================================
// DISPLAY UPDATE
// ==========================================

void updateDisplay() {

  oled.clearBuffer();

  drawEyes();
  drawBattery();
  drawWiFiBars();

  oled.sendBuffer();
}

// ==========================================
// TOUCH SENSOR
// ==========================================

void checkTouch() {

  bool reading = digitalRead(TOUCH_PIN);

  if (reading != lastTouchReading) {
    touchDebounceTimer = millis();
  }

  if (millis() - touchDebounceTimer > TOUCH_DEBOUNCE) {

    if (reading != stableTouchState) {

      stableTouchState = reading;

      if (stableTouchState == HIGH) {

        touchState = !touchState;

        if (touchState) {

          mood = LISTENING;

          Serial.println("JARVIS: LISTENING");
        }
        else {

          mood = HAPPY;

          Serial.println("JARVIS: IDLE");
        }
      }
    }
  }

  lastTouchReading = reading;
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  delay(1500);

  Serial.println();
  Serial.println("==============================");
  Serial.println(" JARVIS ESP32-C3 STARTING");
  Serial.println("==============================");

  // Touch

  pinMode(TOUCH_PIN, INPUT_PULLDOWN);

  Serial.println("Touch initialized.");

  // Battery

  analogReadResolution(12);

  // OLED

  Wire.begin(OLED_SDA, OLED_SCL);

  oled.begin();

  oled.clearBuffer();
  oled.sendBuffer();

  Serial.println("OLED initialized.");

  // WiFi

  WiFi.mode(WIFI_STA);

  WiFi.setSleep(false);

  WiFi.setAutoReconnect(true);

  Serial.println("WiFi initialized.");

  // Start first network

  startWiFiAttempt(0);

  // Battery

  readBattery();

  mood = HAPPY;

  updateDisplay();

  Serial.println("JARVIS READY!");

  Serial.println("==============================");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  // WiFi management

  maintainWiFi();

  // Internet monitoring

  maintainInternet();

  // Touch

  checkTouch();

  // Battery refresh

  if (millis() - batteryTimer >= 2000) {

    batteryTimer = millis();

    readBattery();

    Serial.print("Battery: ");
    Serial.print(batteryVoltage, 2);

    Serial.print("V | ");

    Serial.print(batteryPercent);

    Serial.println("%");
  }

  // OLED refresh

  if (millis() - displayTimer >= 150) {

    displayTimer = millis();

    updateDisplay();
  }

  delay(10);
}
