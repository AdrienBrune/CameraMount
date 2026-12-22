<div align="center">

# 📷 Zigbee Camera Privacy Mount

<p align="center">
  TODO : add image
</p>

*A motorized, privacy-first Zigbee camera mount integrated with Home Assistant via Zigbee2MQTT.*

---

![Version](https://img.shields.io/badge/version-1.0.0-blue.svg)
![Author](https://img.shields.io/badge/author-Adrien%20Brune-orange.svg)
![Language](https://img.shields.io/badge/language-C%2F++-yellow.svg)
![Hardware](https://img.shields.io/badge/hardware-ESP32C6-red.svg)
![Protocol](https://img.shields.io/badge/protocol-Zigbee-blueviolet.svg)
![Platform](https://img.shields.io/badge/platform-Home%20Assistant%20%7C%20Z2M-lightgrey.svg)
![Status](https://img.shields.io/badge/status-active-success.svg)

</div>

## 💡 Introduction

**Zigbee Camera Privacy Mount** is a DIY motorized camera stand designed to guarantee physical privacy while integrating seamlessly into **Home Assistant** via **Zigbee2MQTT (Z2M)**.

Built around a **Seeed Studio XIAO ESP32-C6** and a **servo motor**, this device allows you to tilt/rotate your camera up to **180°**. Its core design focuses on guest privacy: pressing the dedicated **hardware button** immediately turns the camera to face the wall. While disabled via this physical mode, **no remote command from Home Assistant can tilt the camera back**—it must be manually reactivated using the button.

---

## ✨ Key Features

- **Hardware Privacy Lock (Physical Override):** A dedicated button disables the camera by rotating it to face the wall. When active, all remote tilt commands are strictly ignored until manually re-enabled on the device.
- **180° Motorized Tilt:** Smooth servo control allowing the camera angle to be adjusted up to 180° directly from Home Assistant.
- **Status Indicator LEDs:** 
  - 1 × **Zigbee Status LED** (pairing / network connectivity state)
  - 1 × **Privacy / Disable LED** (clearly indicates when the camera is locked facing the wall)
- **Native Zigbee2MQTT (Z2M) Support:** Full integration with Z2M and Home Assistant via custom external converter definitions.

---

## 🛠️ Technical Stack & Hardware

- **Microcontroller:** Seeed Studio XIAO ESP32-C6
- **Actuator:** Servo motor (up to 180° rotation range)
- **Firmware Language:** C++
- **Communication Protocol:** Zigbee
- **Smart Home Platform:** Home Assistant via Zigbee2MQTT