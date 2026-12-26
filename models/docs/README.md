JARVIS Documentation

This directory contains technical documentation for the JARVIS ESP32-C3 project.

Project Hardware

Target board:

- ESP32-C3 Super Mini

Audio input:

- INMP441 I2S Microphone

Audio output:

- MAX98357A I2S Amplifier
- Speaker

Display:

- SSD1306 OLED 128x64

Wake Word Detection

Wake word engine:

- Espressif ESP-SR
- WakeNet9s

Target model:

- "wn9s_hiesp"

Wake phrase:

- Hi ESP

Software Compatibility

- Arduino framework
- ESP32 Arduino Core 2.x compatibility target
- ESP32-C3 architecture

ESP-IDF 6.x-only dependencies are excluded from this project.

Development Guidelines

1. Verify hardware pin assignments before firmware integration.
2. Verify microphone audio capture.
3. Verify WakeNet9s model compatibility.
4. Test offline wake word detection.
5. Integrate OLED animations.
6. Integrate online AI features.

Development Status

Documentation is under development.
