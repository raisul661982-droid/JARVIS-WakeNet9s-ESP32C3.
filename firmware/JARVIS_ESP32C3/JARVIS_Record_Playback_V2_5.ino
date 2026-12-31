/*
  =========================================================
       JARVIS ESP32-C3 SUPER MINI
       RECORD & PLAYBACK V2.5
       SKIP FIRST 0.25 SECOND
  =========================================================

  RECORDING       : 5 seconds
  SKIP            : First 0.25 second
  PLAYBACK        : Remaining 4.75 seconds
  SAMPLE RATE     : 16000 Hz
  VOICE GAIN      : 11.0
  FADE IN         : 15 ms
  FADE OUT        : 20 ms

  Microphone INMP441:
  BCLK/SCK = GPIO 2
  WS       = GPIO 1
  SD       = GPIO 8

  Speaker MAX98357A:
  BCLK     = GPIO 7
  LRC      = GPIO 5
  DIN      = GPIO 6
  SD       = GPIO 10

  References:
  MAX98357A Datasheet:
  https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf

  ESP-IDF Legacy I2S Driver:
  https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/peripherals/i2s.html
*/

#include <Arduino.h>
#include <driver/i2s.h>
#include <string.h>

// =========================================================
// PIN CONFIGURATION
// =========================================================

#define MIC_BCLK       2
#define MIC_WS         1
#define MIC_DIN        8

#define SPK_BCLK       7
#define SPK_LRC        5
#define SPK_DOUT       6
#define AMP_SD         10

// =========================================================
// AUDIO SETTINGS
// =========================================================

#define SAMPLE_RATE       16000
#define RECORD_SECONDS    5
#define RECORD_SAMPLES    (SAMPLE_RATE * RECORD_SECONDS)
#define SKIP_SAMPLES      (SAMPLE_RATE / 4)
#define PLAY_SAMPLES      (RECORD_SAMPLES - SKIP_SAMPLES)
#define MIC_BUFFER_SIZE   256
#define VOICE_GAIN        11.0f
#define FADE_IN_MS        15
#define FADE_OUT_MS       20
#define FADE_IN_SAMPLES   (SAMPLE_RATE * FADE_IN_MS / 1000)
#define FADE_OUT_SAMPLES  (SAMPLE_RATE * FADE_OUT_MS / 1000)

// =========================================================
// AUDIO BUFFERS
// =========================================================

int16_t recordedAudio[RECORD_SAMPLES];
int32_t micBuffer[MIC_BUFFER_SIZE];
int16_t speakerBuffer[MIC_BUFFER_SIZE * 2];
bool i2sInstalled = false;

// =========================================================
// I2S STOP
// =========================================================

void stopI2S() {
  if (i2sInstalled) {
    i2s_driver_uninstall(I2S_NUM_0);
    i2sInstalled = false;
  }
}

// =========================================================
// MICROPHONE START
// =========================================================

bool startMicrophone() {
  stopI2S();

  i2s_config_t config = {};
  config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  config.sample_rate = SAMPLE_RATE;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = 0;
  config.dma_buf_count = 8;
  config.dma_buf_len = MIC_BUFFER_SIZE;
  config.use_apll = false;
  config.tx_desc_auto_clear = false;
  config.fixed_mclk = 0;

  esp_err_t result = i2s_driver_install(I2S_NUM_0, &config, 0, NULL);
  if (result != ESP_OK) {
    Serial.println("MIC I2S install FAILED");
    return false;
  }

  i2sInstalled = true;

  i2s_pin_config_t pins = {};
  pins.bck_io_num = MIC_BCLK;
  pins.ws_io_num = MIC_WS;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = MIC_DIN;

  if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) {
    Serial.println("MIC pin setup FAILED");
    stopI2S();
    return false;
  }

  i2s_zero_dma_buffer(I2S_NUM_0);
  Serial.println("Microphone READY");
  return true;
}

// =========================================================
// RECORD AUDIO - 5 SECONDS
// =========================================================

bool recordAudio() {
  Serial.println();
  Serial.println("========== RECORDING START ==========");

  if (!startMicrophone()) return false;

  size_t bytesRead = 0;
  int totalSamples = 0;
  uint32_t startTime = millis();
  int lastSecond = -1;
  int32_t peak = 0;

  while (totalSamples < RECORD_SAMPLES) {
    esp_err_t result = i2s_read(
      I2S_NUM_0, micBuffer, sizeof(micBuffer), &bytesRead, portMAX_DELAY
    );

    if (result != ESP_OK || bytesRead == 0) continue;

    int samplesRead = bytesRead / sizeof(int32_t);

    for (int i = 0; i < samplesRead; i++) {
      if (totalSamples >= RECORD_SAMPLES) break;

      int32_t sample = micBuffer[i];
      int32_t magnitude = abs(sample);
      if (magnitude > peak) peak = magnitude;

      int32_t converted = sample >> 14;
      if (converted > 32767) converted = 32767;
      if (converted < -32768) converted = -32768;

      recordedAudio[totalSamples++] = (int16_t)converted;
    }

    int currentSecond = (millis() - startTime) / 1000;
    if (currentSecond != lastSecond) {
      lastSecond = currentSecond;
      Serial.print("Recording: ");
      Serial.print(min(currentSecond + 1, RECORD_SECONDS));
      Serial.print(" / ");
      Serial.println(RECORD_SECONDS);
    }
  }

  Serial.println("Recording COMPLETE");
  Serial.print("Peak: ");
  Serial.println(peak);
  return true;
}

// =========================================================
// APPLY FADE TO SELECTED PLAYBACK SECTION
// =========================================================

void applyFadeToPlayback() {
  for (int i = 0; i < PLAY_SAMPLES; i++) {
    float fade = 1.0f;

    if (i < FADE_IN_SAMPLES) {
      fade = (float)i / FADE_IN_SAMPLES;
    }

    int fadeOutStart = PLAY_SAMPLES - FADE_OUT_SAMPLES;
    if (i >= fadeOutStart) {
      float fadeOut = (float)(PLAY_SAMPLES - 1 - i) / FADE_OUT_SAMPLES;
      if (fadeOut < fade) fade = fadeOut;
    }

    if (fade < 0.0f) fade = 0.0f;

    int sourceIndex = SKIP_SAMPLES + i;
    float value = recordedAudio[sourceIndex] * fade;

    if (value > 32767.0f) value = 32767.0f;
    if (value < -32768.0f) value = -32768.0f;

    recordedAudio[sourceIndex] = (int16_t)value;
  }
}

// =========================================================
// SPEAKER START
// =========================================================

bool startSpeaker() {
  stopI2S();

  i2s_config_t config = {};
  config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  config.sample_rate = SAMPLE_RATE;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = 0;
  config.dma_buf_count = 8;
  config.dma_buf_len = 128;
  config.use_apll = false;
  config.tx_desc_auto_clear = true;
  config.fixed_mclk = 0;

  esp_err_t result = i2s_driver_install(I2S_NUM_0, &config, 0, NULL);
  if (result != ESP_OK) {
    Serial.println("SPEAKER I2S install FAILED");
    return false;
  }

  i2sInstalled = true;

  i2s_pin_config_t pins = {};
  pins.bck_io_num = SPK_BCLK;
  pins.ws_io_num = SPK_LRC;
  pins.data_out_num = SPK_DOUT;
  pins.data_in_num = I2S_PIN_NO_CHANGE;

  if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) {
    Serial.println("SPEAKER pin setup FAILED");
    stopI2S();
    return false;
  }

  i2s_zero_dma_buffer(I2S_NUM_0);

  int16_t silence[256] = {};
  size_t bytesWritten = 0;

  for (int i = 0; i < 8; i++) {
    i2s_write(I2S_NUM_0, silence, sizeof(silence), &bytesWritten, portMAX_DELAY);
  }

  digitalWrite(AMP_SD, HIGH);
  Serial.println("Speaker READY");
  return true;
}

// =========================================================
// PLAY ONLY LAST 4.75 SECONDS
// =========================================================

void playRecordedAudio() {
  Serial.println();
  Serial.println("========== PLAYBACK START ==========");
  Serial.println("First 0.25 second SKIPPED");
  Serial.println("Playing remaining 4.75 seconds");

  applyFadeToPlayback();

  size_t bytesWritten = 0;
  int position = 0;

  while (position < PLAY_SAMPLES) {
    int count = min(MIC_BUFFER_SIZE, PLAY_SAMPLES - position);

    for (int i = 0; i < count; i++) {
      int sourceIndex = SKIP_SAMPLES + position + i;
      float amplified = recordedAudio[sourceIndex] * VOICE_GAIN;

      if (amplified > 32767.0f) amplified = 32767.0f;
      if (amplified < -32768.0f) amplified = -32768.0f;

      int16_t output = (int16_t)amplified;
      speakerBuffer[i * 2] = output;
      speakerBuffer[i * 2 + 1] = output;
    }

    i2s_write(
      I2S_NUM_0, speakerBuffer,
      count * 2 * sizeof(int16_t),
      &bytesWritten, portMAX_DELAY
    );

    position += count;
  }

  Serial.println("Playback COMPLETE");
}

// =========================================================
// SETUP
// =========================================================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("==================================");
  Serial.println(" JARVIS RECORD & PLAYBACK V2.5");
  Serial.println("==================================");

  pinMode(AMP_SD, OUTPUT);
  digitalWrite(AMP_SD, HIGH);

  Serial.println("Gain: 11");
  Serial.println("Recording: 5 seconds");
  Serial.println("Skipping: 0.25 second");
  Serial.println("Playback: 4.75 seconds");
  Serial.println("Fade in: 15 ms");
  Serial.println("Fade out: 20 ms");
}

// =========================================================
// LOOP - CONTINUOUS TEST
// =========================================================

void loop() {
  Serial.println();
  Serial.println("******** NEW CYCLE ********");

  if (!recordAudio()) {
    Serial.println("Recording error");
    delay(1000);
    return;
  }

  stopI2S();

  if (!startSpeaker()) {
    Serial.println("Speaker error");
    delay(1000);
    return;
  }

  playRecordedAudio();
  stopI2S();

  Serial.println("Cycle COMPLETE");
  Serial.println("Next recording in 2 seconds");
  delay(2000);
}
