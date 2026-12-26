JARVIS – ESP32-C3 WakeNet9s

An offline-first wake word detection project for the ESP32-C3 Super Mini using Espressif ESP-SR WakeNet9s.

Project Overview

JARVIS is a voice-activated AI assistant project designed for the ESP32-C3 Super Mini.

The main goal is to detect a wake word locally on the device without requiring an internet connection.

Target wake phrase: Hi ESP

Hardware

- ESP32-C3 Super Mini
- INMP441 I2S Microphone
- SSD1306 128x64 OLED Display
- MAX98357A I2S Audio Amplifier
- Speaker

Wake Word Engine

- Espressif ESP-SR
- WakeNet9s
- Target model: "wn9s_hiesp"
- WakeNet model data: "wn9_data"
- WakeNet model index: "wn9_index"

Main Features

- Offline wake word detection
- Local microphone audio capture
- ESP32-C3 compatibility
- OLED robot face interface
- Online AI assistant integration (planned)
- Bengali and English voice interaction (planned)

Development Environment

- Arduino IDE / ArduinoDroid
- ESP32 Arduino Core 2.x compatibility target
- ESP32-C3 Super Mini

The project will avoid dependencies requiring ESP-IDF 6.x.

Project Structure

JARVIS-WakeNet9s-ESP32C3/
├── README.md
├── firmware/
│   └── JARVIS/
├── models/
│   └── README.md
├── docs/
│   └── README.md
└── examples/
    └── README.md

Development Status

This project is under development.

WakeNet9s model integration, microphone input, firmware compatibility, and hardware testing will be implemented and verified step by step.

Important Notes

- The actual WakeNet model files must come from a legitimate Espressif model package.
- Placeholder model files will not be treated as working models.
- Hardware pin assignments must be verified before final firmware integration.

License

To be determined.
