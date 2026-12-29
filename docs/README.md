
# JARVIS Documentation

This directory contains technical documentation for the JARVIS ESP32-C3 project.

## Project Hardware

### Target Board

- ESP32-C3 Super Mini

### Audio Input

- INMP441 I2S Microphone

### Audio Output

- MAX98357A I2S Amplifier
- 4Ω 3W Speaker

### Display

- SSD1306 OLED 128x64

### Motion Sensor

- MPU6050 Accelerometer and Gyroscope Module

### Touch Sensor

- TTP223 Capacitive Touch Sensor

## Hardware Pin Connections

### I2C Bus – OLED and MPU6050

The SSD1306 OLED and MPU6050 share the same I2C bus.

| Signal | ESP32-C3 GPIO | Modules |
|---|---|---|
| SDA | GPIO0 | OLED + MPU6050 |
| SCL | GPIO3 | OLED + MPU6050 |
| VCC | 3.3V | OLED + MPU6050 |
| GND | GND | OLED + MPU6050 |

Typical I2C addresses:

- SSD1306 OLED: `0x3C`
- MPU6050: `0x68`
- MPU6050 alternative address: `0x69` (AD0 pin dependent)

Both devices share the same SDA and SCL lines.

### TTP223 Touch Sensor

| TTP223 Pin | ESP32-C3 GPIO |
|---|---|
| VCC | 3.3V |
| GND | GND |
| OUT | GPIO10 |

TTP223 provides touch detection for JARVIS interaction.

### Audio Hardware

The INMP441 microphone and MAX98357A amplifier use I2S communication.

Exact audio GPIO assignments are maintained in the firmware hardware configuration.

## Wake Word Detection

Wake word engine:

- Espressif ESP-SR
- WakeNet9s

Target model:

- `wn9s_hiesp`

Wake phrase:

- Hi ESP

Model files:

- `wn9_data`
- `wn9_index`

## Software Compatibility

- Arduino framework
- ESP32 Arduino Core 2.x compatibility target
- ESP32-C3 architecture

ESP-IDF 6.x-only dependencies are excluded from this project.

## Development Guidelines

1. Verify hardware pin assignments before firmware integration.
2. Verify microphone audio capture.
3. Verify WakeNet9s model compatibility.
4. Test offline wake word detection.
5. Integrate OLED animations.
6. Integrate MPU6050 motion sensing.
7. Integrate TTP223 touch detection.
8. Integrate online AI features.

## MPU6050 Development

Planned functions:

- Accelerometer data reading.
- Gyroscope data reading.
- Motion detection.
- Orientation sensing.
- Future robot interaction.

## TTP223 Development

Planned functions:

- Touch detection.
- Touch-controlled robot interaction.
- Touch-based emotion changes.
- User interaction commands.

## Development Status

Documentation and hardware integration are under development.

All hardware connections and software features will be tested step by step.

## Important Notes

- OLED and MPU6050 share the I2C bus.
- Check I2C addresses during hardware testing.
- Verify 3.3V logic compatibility.
- Verify GPIO assignments before final firmware integration.
- Wake word detection is intended to work offline.
