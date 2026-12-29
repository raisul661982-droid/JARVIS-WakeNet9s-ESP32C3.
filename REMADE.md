# JARVIS – WakeNet9s Model Documentation

## Overview

This directory contains documentation for the offline wake word detection models used in the JARVIS ESP32-C3 project.

Target wake phrase: **Hi ESP**

## Wake Word Engine

- Framework: Espressif ESP-SR
- Detection engine: WakeNet9s
- Target model: `wn9s_hiesp`
- Model data file: `wn9_data`
- Model index file: `wn9_index`

## Target Hardware

- ESP32-C3 Super Mini
- INMP441 I2S Microphone

## Model Requirements

The actual WakeNet model files must come from a legitimate Espressif ESP-SR model package.

Required model components:

- `wn9_data`
- `wn9_index`

Placeholder files are not valid working models.

## Model Integration

1. Obtain the correct ESP-SR model package.
2. Verify the target model name.
3. Check model data and index files.
4. Prepare model access for ESP32-C3 firmware.
5. Test offline wake word detection.

## Audio Input

The INMP441 microphone provides digital audio input through the ESP32-C3 I2S interface.

Audio configuration and GPIO assignments will be documented in the firmware and hardware documentation.

## Hardware Support

- SSD1306 OLED display
- MPU6050 accelerometer and gyroscope
- TTP223 capacitive touch sensor
- MAX98357A I2S audio amplifier
- Speaker

### Shared I2C Bus

The SSD1306 OLED and MPU6050 share the same I2C bus.

| I2C Signal | ESP32-C3 GPIO |
|---|---|
| SDA | GPIO0 |
| SCL | GPIO3 |

Typical I2C addresses:

- OLED: `0x3C`
- MPU6050: `0x68` (or `0x69` depending on AD0)

### TTP223 Touch Sensor

| TTP223 Pin | ESP32-C3 GPIO |
|---|---|
| VCC | 3.3V |
| GND | GND |
| OUT | GPIO10 |

These peripherals are separate from the WakeNet model files and do not replace microphone-based wake word detection.

## Important Notes

- WakeNet9s model compatibility must be verified for ESP32-C3.
- Model files must be genuine and complete.
- Model names must match the firmware configuration.
- Placeholder models are not functional wake word models.
- Offline detection must work without an internet connection.

## Development Status

WakeNet9s model integration and offline wake word testing are under development.

## License and Model Sources

Model licensing and redistribution requirements must follow the original Espressif ESP-SR package terms.
