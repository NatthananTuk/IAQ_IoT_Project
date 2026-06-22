# IoT-Based Home Indoor Air Quality Monitoring and Control System

**Author:** Natthanan Tukkinsathian  
**Institution:** Final Year Individual Project (EEEE3001)  
**Supervisor:** Dr. Minglei You  
**Date:** May 2025

---

## Overview

A real-time Indoor Air Quality (IAQ) monitoring and control system built with an **ESP32** microcontroller. The system reads multiple air quality sensors, displays data on an OLED screen, publishes readings to a **Raspberry Pi MQTT broker**, and controls a fan and RGB LED automatically based on air quality thresholds — or manually via a **Node-RED dashboard**.

## System Architecture

```
[ESP32 + Sensors] --MQTT--> [Raspberry Pi (Mosquitto Broker)] ---> [Node-RED Dashboard]
                                                                          |
                                                               [User Manual Control]
```

## Hardware Components

| Component | Sensor / Module | Measures |
|-----------|----------------|----------|
| Microcontroller | ESP32 | — |
| Temperature & Humidity | DHT22 | °C, % RH |
| Carbon Monoxide | MQ7 | CO (ppm) |
| CO₂ & TVOC | SGP30 (I²C) | eCO₂ (ppm), TVOC (ppb) |
| Particulate Matter | DFRobot Air Quality Sensor (I²C) | PM1.0, PM2.5, PM10 (µg/m³) |
| Display | SSD1306 OLED 128×64 | — |
| Actuators | RGB LED + PWM Fan | — |

## Software Stack

- **Firmware:** Arduino (C++) on ESP32
- **Protocol:** MQTT (port 1883)
- **Broker:** Mosquitto on Raspberry Pi
- **Dashboard:** Node-RED (gauges, graphs, manual control)

## MQTT Topics

| Direction | Topic | Value |
|-----------|-------|-------|
| Publish | `sensor/dht22/Temperature` | °C |
| Publish | `sensor/dht22/Humidity` | % |
| Publish | `sensor/MQ7/CO` | ppm |
| Publish | `sensor/SGP30/TVOC` | ppb |
| Publish | `sensor/SGP30/eCO2` | ppm |
| Publish | `sensor/DFRobot/PM1` | µg/m³ |
| Publish | `sensor/DFRobot/PM2.5` | µg/m³ |
| Publish | `sensor/DFRobot/PM10` | µg/m³ |
| Subscribe | `control/mode` | `true` (manual) / `false` (auto) |
| Subscribe | `control/fan` | 0–255 (PWM speed) |
| Subscribe | `control/led` | `ON` / `OFF` |

## Auto-Control Thresholds (Poor Air Quality)

| Parameter | Threshold |
|-----------|-----------|
| eCO₂ | ≥ 1000 ppm |
| TVOC | ≥ 1400 ppb |
| PM2.5 | ≥ 120 µg/m³ |
| CO | ≥ 100 ppm |

When any threshold is exceeded in **Auto Mode**: Fan → full speed, LED → RED.  
When all values are within limits: Fan → off, LED → GREEN.

## Getting Started

### 1. Prerequisites (Arduino Libraries)

Install these via the Arduino IDE Library Manager:

- `EspMQTTClient`
- `DHT sensor library` (Adafruit)
- `MQ7`
- `Adafruit SGP30`
- `Adafruit SSD1306`
- `Adafruit GFX Library`
- `DFRobot_AirQualitySensor`

### 2. Configure Wi-Fi & MQTT

Open `src/IAQ_monitor/IAQ_monitor.ino` and update:

```cpp
EspMQTTClient client(
  "YOUR_WIFI_SSID",       // ← change
  "YOUR_WIFI_PASSWORD",   // ← change
  "YOUR_RASPI_IP",        // ← find with `ifconfig` on Raspberry Pi
  "AirQualitySensor",
  1883
);
```

### 3. Raspberry Pi Setup

```bash
# Install Mosquitto MQTT broker
sudo apt install mosquitto mosquitto-clients -y
sudo systemctl enable mosquitto

# Install Node-RED
bash <(curl -sL https://raw.githubusercontent.com/node-red/linux-installers/master/deb/update-nodejs-and-nodered)
sudo systemctl enable nodered
```

### 4. Flash to ESP32

1. Open `src/IAQ_monitor/IAQ_monitor.ino` in Arduino IDE
2. Select board: **ESP32 Dev Module**
3. Upload

## Repository Structure

```
IAQ_IoT_Project/
├── src/
│   └── IAQ_monitor/
│       └── IAQ_monitor.ino   # Main firmware
├── docs/
│   └── thesis.pdf            # Full project dissertation
└── README.md
```

## Thesis

The full dissertation is available in [`docs/thesis.pdf`](docs/thesis.pdf).

## License

This project was developed as a Final Year Individual Project.  
Feel free to use and adapt for educational purposes.
