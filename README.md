# Greenhouse OS

A unified, autonomous IoT firmware for ESP8266-based greenhouse and planter automation.

## Overview
Greenhouse OS provides a standardized, modular platform for managing environmental sensors and actuators. It supports both 2-relay and 4-relay hardware configurations through a single firmware image, featuring local autonomous logic, state persistence, and encrypted communication.

## Core Features
- **Unified Hardware Support:** Single codebase for 2-relay and 4-relay nodes.
- **Autonomous Edge Logic:** Local sensor-to-actuator control (Relay 1) that functions without internet connectivity.
- **Auto-Detecting I2C Expansion:** Intelligent scanning for BME280 sensors with automatic fallback to DHT.
- **Secure Communication:** SSL/TLS encryption (Port 8883) via WiFiClientSecure.
- **State Persistence:** Binary configuration and relay state storage using LittleFS for recovery after power cycles.

## Hardware Specification

### Standard Pinout (NodeMCU/D1 Mini)
| Component | Pin | GPIO | Function |
| :--- | :--- | :--- | :--- |
| **I2C SDA** | D2 | 4 | Sensor Expansion (BME280, etc.) |
| **I2C SCL** | D1 | 5 | Sensor Expansion |
| **DHT Sensor** | D4 | 2 | Primary Environment Monitoring |
| **Analog In** | A0 | - | Soil Moisture / Light Sensor |
| **Relay 1** | D5 | 14 | Primary Actuator (Autonomous) |
| **Relay 2** | D6 | 12 | Secondary Actuator |
| **Relay 3** | D7 | 13 | Tertiary Actuator (4-Relay Only) |
| **Relay 4** | D8 | 15 | Quaternary Actuator (4-Relay Only) |

### Supported Hardware Types
1. **2-Relay Node:** Optimized for smart planters and small environmental control.
2. **4-Relay Hub:** Designed for full greenhouse automation.

## Configuration

### 1. Credentials & Feeds
Edit `secrets.h` with your network, Adafruit IO details, and desired feed names:
```cpp
#define WLAN_SSID   "YourSSID"
#define WLAN_PASS   "YourPassword"
#define AIO_USERNAME "YourUsername"
#define AIO_KEY      "YourAIOKey"

// Customize feed names here
#define FEED_TEMP_NAME  "os-temp"
#define FEED_RELAY1_NAME "relay1"
```

### 2. Device Type
Set your hardware type in `firmware.ino` by toggling the definitions:
```cpp
//#define DEVICE_TYPE_2_RELAY
#define DEVICE_TYPE_4_RELAY
```

## MQTT Feeds
The OS expects the feeds defined in `secrets.h` to exist on Adafruit IO. By default, these are:
- **Data (Publish):** `os-temp`, `os-hum`, `os-analog`
- **Control (Subscribe):** `relay1`, `relay2`, `relay3`, `relay4`
- **Logic (Subscribe):** `os-auto` (ON/OFF toggle for autonomous control)

## Setup Instructions
1. Install the following libraries in the Arduino IDE:
   - Adafruit MQTT Library
   - Adafruit Unified Sensor
   - DHT sensor library
   - Adafruit BME280 Library
2. Configure `secrets.h`.
3. Select your `DEVICE_TYPE` in `firmware.ino`.
4. Upload to your ESP8266.
5. (First boot only) The device will initialize the LittleFS partition and create the default configuration.

## Technical Notes
- **Active-Low Relays:** The firmware is configured for active-low relay modules.
- **Persistence:** Configuration updates from the dashboard are written to flash memory immediately to ensure persistence across reboots.
- **D8 Note:** GPIO 15 (D8) must be low at boot. Ensure your relay module does not force this pin high, or the ESP8266 will fail to start.
