# 🚗 Smart OBD-II Diagnostic Interface
### Predictive Vehicle Health Monitor with Edge-Based Fault Correlation

> **Course:** SWE555 – Embedded Software Engineering | King Fahd University of Petroleum and Minerals  
> **Author:** Mojtaba Almadan

---

## 📖 Overview

An **ESP32-based OBD-II diagnostic system** that monitors vehicle health in real time via an **ELM327 adapter**. Instead of simply displaying raw sensor values, this system applies a **rule-based expert engine** to detect dangerous *combinations* of parameters — such as high coolant temperature *and* low RPM drop — and triggers immediate LED/buzzer alerts. Live data is served through an on-device web dashboard.

---

## ✨ Features

- 🔌 Reads live vehicle parameters via **ELM327** over UART/Bluetooth
- 🧠 Rule-based fault correlation engine (no ML — pure deterministic logic)
- ⚡ Real-time multitasking via **FreeRTOS** (task priorities & queues)
- 🔔 LED + buzzer alerts on fault detection
- 🌐 Web server interface for live monitoring

---

## 🗂️ Project Structure

```
SMARTOBDII-FINAL/
├── include/                  # Header files
│   ├── alert_manager.h
│   ├── config.h
│   ├── globals.h
│   ├── obd_client.h
│   ├── rule_engine.h
│   └── web_server.h
├── src/                      # Source files
│   ├── main.cpp
│   ├── alert_manager.cpp
│   ├── obd_client.cpp
│   ├── rule_engine.cpp
│   └── web_server.cpp
├── lib/                      # External libraries
├── test/                     # Unit & integration tests
├── data/
│   └── index.html            # Filesystem data (LittleFS)
├── platformio.ini            # PlatformIO build config
├── upload_littlefs.py        # Script to upload LittleFS image
└── README.md
```

---

## 🔧 Hardware Components

| Component | Part | Purpose |
|---|---|---|
| Microcontroller | ESP32-WROOM-32 | Main processor with FreeRTOS support |
| OBD-II Adapter | ELM327 | Read vehicle parameters via OBD-II protocol |
| Alerts | LED + Buzzer | Visual and audio warnings |
| Power | USB / OBD-II Port | Power supply |

---

## 📊 Monitored OBD-II Parameters

| Parameter | PID | Purpose |
|---|---|---|
| Engine Coolant Temperature | `0x05` | Detect overheating |
| Engine RPM | `0x0C` | Engine operation status |
| Vehicle Speed | `0x0D` | Driving context |
| Throttle Position | `0x11` | Detect aggressive acceleration |

---

## ⚙️ FreeRTOS Task Design

| Task | Priority | Period | Function |
|---|---|---|---|
| `OBD Reader` | High | 100 ms | Query PIDs from ELM327 |
| `Fault Detector` | Medium | 200 ms | Evaluate rules, trigger alerts |
| `Web Server` | Low | Event-driven | Serve live dashboard |

---

## 🧠 Fault Detection Rules

| Rule | Condition | Action |
|---|---|---|
| Overheat Warning | Coolant Temp > 100°C | LED + Buzzer |
| High RPM Alert | RPM > 5000 for 10 sec | LED |
| Aggressive Acceleration | Throttle > 80% in 2 sec | Buzzer |
---

## 🚀 Getting Started

### Prerequisites

- [PlatformIO IDE](https://platformio.org/) (VS Code extension recommended)
- ESP32 board support package
- Required libraries (configured in `platformio.ini`)

### Build & Flash

```bash
# Clone the repository
git clone https://github.com/mjs19999/SmartOBDII-Final.git
cd SmartOBDII-Final

# Build the project
pio run

# Upload firmware
pio run --target upload

# Upload LittleFS filesystem (web assets)
pio run --target uploadfs
```

### Monitor Serial Output

```bash
pio device monitor --baud 115200
```


> **Note:** A Wokwi simulation with a Python OBD-II data generator can be used if no physical vehicle is available.

---

## 📐 Architecture

The system follows two key design patterns:

- **Channel Pattern** — FreeRTOS queues decouple data producers (CAN Reader) from consumers (Fault Detector, Logger)
- **Observer Pattern** — The alert subsystem (LED, buzzer, SD) subscribes to fault events from the rule engine

---

## 📄 License

This project is submitted as academic coursework for **SWE555 at KFUPM**. All rights reserved by the author.
