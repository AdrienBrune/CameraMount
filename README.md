<div align="center">

# 📷 DIY Zigbee Motorized Camera Mount

<p align="center">
  <img width="500" height="400" alt="image" src="https://github.com/user-attachments/assets/aabc4861-f5c4-4ec6-98e4-ed0eb2045779" />

</p>

*A custom 3D-printed, 180° pan motorized camera mount powered by an ESP32, running natively on Zigbee for seamless Home Assistant integration.*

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

Welcome to the **DIY Zigbee Motorized Camera Mount** project! This device bridges custom hardware design and home automation by offering a smart, rotatable mount for your security or monitoring cameras. 

Built around an **Seeed Studio XIAO ESP32-C6** microcontroller communicating via the **Zigbee** protocol, the mount integrates into **Home Assistant Z2M** with an external converter file provided in source code. This device requires no cloud services or complex bridges. Inside the sleek custom enclosure, a precision servomotor provides a **180° tilt and rotation range**, allowing you to adjust your camera's field of view directly from your dashboard or via automation routines.

---

## ✨ Key Features

- **180° Motorized Tilt:** Smooth servo control allowing the camera angle to be adjusted up to 180° directly from Home Assistant.
- **Zigbee button** for zigbee factory reset operation
- **Status Indicator LED** for zigbee operations (factory reset / data sending)
- **Native Zigbee2MQTT (Z2M) Support:** Full integration with Z2M and Home Assistant via custom external converter definitions.

---

## 🛠️ Technical Stack & Hardware

- **Microcontroller:** Seeed Studio XIAO ESP32-C6
- **Actuator:** Servo motor (up to 180° rotation range)
- **Firmware Language:** C++
- **Communication Protocol:** Zigbee
- **Smart Home Platform:** Home Assistant (Zigbee2MQTT)
