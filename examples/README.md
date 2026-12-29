# JARVIS Examples

This directory contains example sketches and tests for the JARVIS ESP32-C3 project.

The examples are designed to test individual hardware components before integrating them into the main JARVIS firmware.

## Target Hardware

- ESP32-C3 Super Mini
- INMP441 I2S Microphone
- MAX98357A I2S Amplifier
- 4Ω 3W Speaker
- SSD1306 OLED 128x64
- MPU6050 Accelerometer and Gyroscope
- TTP223 Capacitive Touch Sensor

## Hardware Pin Connections

### I2C Bus – OLED and MPU6050

The OLED and MPU6050 share the same I2C bus.

| Signal | ESP32-C3 GPIO |
|---|---|
| SDA | GPIO0 |
| SCL | GPIO3 |
| VCC | 3.3V |
| GND | GND |

Typical I2C addresses:

- SSD1306 OLED: `0x3C`
- MPU6050: `0x68`
- MPU6050 alternative: `0x69` (AD0 dependent)

### INMP441 Microphone

| INMP441 Pin | ESP32-C3 GPIO |
|---|---|
| SCK | GPIO2 |
| WS | GPIO1 |
| SD | GPIO8 |
| VDD | 3.3V |
| GND | GND |

### MAX98357A Amplifier

| MAX98357A Pin | ESP32-C3 GPIO |
|---|---|
| BCLK | GPIO7 |
| LRC | GPIO5 |
| DIN | GPIO6 |
| VIN | According to module requirements |
| GND | GND |

Speaker: 4Ω 3W.

### TTP223 Touch Sensor

| TTP223 Pin | Connection |
|---|---|
| VCC | 3.3V |
| GND | GND |
| OUT | GPIO10 |

## Available and Planned Examples

The following examples are planned for individual hardware testing:

### 1. I2C Scanner

Purpose:
- Detect connected I2C devices.
- Find OLED and MPU6050 addresses.
- Verify shared I2C bus communication.

### 2. OLED Display Test

Purpose:
- Initialize SSD1306 OLED.
- Display text and graphics.
- Verify display communication.

### 3. MPU6050 Sensor Test

Purpose:
- Read accelerometer values.
- Read gyroscope values.
- Detect movement and orientation changes.

### 4. TTP223 Touch Test

Purpose:
- Detect touch input.
- Read sensor output.
- Test touch-based interaction.

### 5. INMP441 Microphone Test

Purpose:
- Capture audio using I2S.
- Verify microphone communication.
- Test audio recording.

### 6. MAX98357A Speaker Test

Purpose:
- Initialize I2S audio output.
- Play test audio.
- Verify speaker output.

### 7. WakeNet9s Test

Purpose:
- Integrate the Espressif ESP-SR WakeNet9s engine.
- Load the `wn9s_hiesp` model.
- Test offline wake word detection.

Target wake phrase:

`Hi ESP`

## Development Guidelines

1. Test one hardware component at a time.
2. Verify GPIO connections before uploading sketches.
3. Check I2C addresses before sensor integration.
4. Verify microphone recording before WakeNet integration.
5. Verify speaker output independently.
6. Use genuine Espressif WakeNet model files.
7. Do not use placeholder model data.
8. Preserve known-working test configurations.
9. Integrate tested components into the main firmware step by step.

## Software Compatibility

- Arduino framework.
- ESP32 Arduino Core 2.x compatibility target.
- ESP32-C3 architecture.

ESP-IDF 6.x-only dependencies are excluded from this project.

## Offline Operation

The initial JARVIS system is designed for offline operation.

Wake word detection should work locally without an internet connection.

Online AI features will be integrated separately in a future development stage.

## Important Notes

- OLED and MPU6050 share GPIO0 (SDA) and GPIO3 (SCL).
- Check the I2C address of each connected device.
- Verify 3.3V logic compatibility.
- Keep microphone and amplifier I2S connections consistent with the firmware.
- Verify GPIO assignments before combining individual test sketches.
- Test each component independently before full integration.

## Development Status

Examples are under development.

Individual hardware tests will be added and verified before integration into the main JARVIS firmware.
