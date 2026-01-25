<div align="center">

<img src="path/to/akatsuki-logo.png" alt="Akatsuki Medical Logo" width="120" height="120"/>

# 暁 Smart Incubator Monitoring System

### Real-time vital signs monitoring for neonatal care

[![Flutter](https://img.shields.io/badge/Flutter-02569B?style=for-the-badge&logo=flutter&logoColor=white)](https://flutter.dev)
[![Arduino](https://img.shields.io/badge/Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc)
[![Python](https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white)](https://www.python.org)
[![Flask](https://img.shields.io/badge/Flask-000000?style=for-the-badge&logo=flask&logoColor=white)](https://flask.palletsprojects.com)

</div>

---

## 📋 Overview

A comprehensive IoT-based incubator monitoring system designed to ensure the safety and well-being of neonatal patients. The system provides real-time monitoring of critical vital signs with intelligent alert mechanisms and automated temperature control.

### ✨ Key Features

- **Real-time Temperature Monitoring** - Continuous tracking with automatic heating control
- **Heart Rate Detection** - Monitors infant heart rate (optimal range: 100-160 BPM)
- **Humidity Control** - Maintains ideal humidity levels (40-60%)
- **Jaundice Detection** - Skin color analysis for early jaundice identification
- **Multi-layered Alert System** - Mobile app notifications + audio buzzer for power failures
- **Smart Climate Control** - Automated fan and heater activation based on temperature thresholds
- **Cross-platform Mobile App** - Real-time monitoring dashboard for medical staff

---

## 🎥 Demo

> [**Video Demonstration**](https://drive.google.com/drive/folders/16rFYmEwx5w7cniqJGU104aTQ6RsON0H4?usp=sharing)

---

## 📱 Mobile Application

The Flutter-based mobile application provides a beautiful, intuitive interface for monitoring all vital parameters in real-time.

<div align="center">

### Application Screenshots

<table>
<tr>
<td align="center" width="50%">

**Main Dashboard**

![Mobile App Screenshot 1](flutter_app/Monitorly/Screenshot_20251001_000928.png)

*Real-time vital signs monitoring with status indicators*

</td>
<td align="center" width="50%">

**Alert Interface**

![Mobile App Screenshot 2](flutter_app/Monitorly/Screenshot_20251001_001312.png)

*Intelligent alert system with acknowledgment controls*

</td>
</tr>
</table>

</div>

### 📊 Mobile App Features

- **Live Connection Status** - Visual indicator showing real-time connectivity
- **Priority-based Alerts** - Critical warnings displayed with 30-second cooldown
- **Color-coded Cards** - Visual warnings for abnormal readings
- **Alert Acknowledgment** - Dismiss alerts to prevent notification fatigue
- **Responsive Design** - Optimized for various screen sizes

---

## 🔧 Hardware Setup

<div align="center">

![Hardware Setup](flutter_app/Monitorly/20251008_205404.jpg)

*Complete incubator hardware assembly with sensors and control systems*

</div>

### 🛠️ Components

| Component | Purpose | Specification |
|-----------|---------|---------------|
| **Arduino Board** | Main controller | Processes sensor data and controls actuators |
| **DHT22 Sensor** | Temperature & Humidity | Measures ambient conditions |
| **Heart Rate Sensor** | Pulse Detection | Monitors infant heart rate (100-160 BPM) |
| **Color Sensor** | Skin Analysis | Detects potential jaundice indicators |
| **Heating Lamp** | Temperature Control | Maintains optimal warmth |
| **Cooling Fan** | Climate Regulation | Activates above 36.8°C threshold |
| **Buzzer** | Audio Alert | Emergency notification for power failures |
| **Power Supply** | System Power | Ensures continuous operation |

### 🌡️ Temperature Control Logic

```
IF Temperature < 36.8°C:
    → Heating lamp: ON
    → Cooling fan: OFF
    
IF Temperature ≥ 36.8°C:
    → Heating lamp: OFF
    → Cooling fan: ON
```

---

## 🏗️ System Architecture

```
┌─────────────────┐
│  Arduino Board  │ ← Sensors (Temp, HR, Humidity, Color)
│   + Sensors     │
└────────┬────────┘
         │ Serial USB
         ↓
┌─────────────────┐
│  Flask Server   │ ← Reads serial data via Python
│   (Python)      │ ← Exposes REST API endpoints
└────────┬────────┘
         │ HTTP/JSON
         ↓
┌─────────────────┐
│  Flutter App    │ ← Polls /api/data every 2 seconds
│   (Mobile)      │ ← Displays real-time monitoring
└─────────────────┘
```

---

## 🚀 Getting Started

### Prerequisites

- **Hardware**: Arduino board with sensors (see components list)
- **Software**: 
  - Arduino IDE
  - Python 3.7+
  - Flutter SDK
  - Mobile device or emulator

### 📥 Installation

#### 1️⃣ Arduino Setup

1. Connect all sensors to the Arduino board according to your circuit diagram
2. Upload the Arduino sketch to your board
3. Note the COM port (e.g., COM7 on Windows, /dev/ttyUSB0 on Linux)

#### 2️⃣ Server Setup

```bash
# Install Python dependencies
pip install flask flask-cors pyserial

# Update Arduino port in server.py
# ARDUINO_PORT = 'COM7'  # Change to your port

# Run the server
python server.py
```

The server will display your local IP address. **Note this IP for the mobile app configuration.**

#### 3️⃣ Mobile App Setup

```bash
# Navigate to Flutter project directory
cd incubator_monitor_app

# Install dependencies
flutter pub get

# Update server URL in main.dart
# String serverUrl = 'http://YOUR_IP:5000/api/data';

# Run the app
flutter run
```

---

## 📊 Monitoring Parameters

| Parameter | Normal Range | Alert Threshold |
|-----------|--------------|-----------------|
| **Temperature** | 35.0 - 37.5°C | Outside range → Critical |
| **Humidity** | 40 - 60% | Outside range → Warning |
| **Heart Rate** | 100 - 160 BPM | Outside range → Critical |
| **Skin Color** | Normal pink tone | Yellow tint → Jaundice alert |

---

## 🔔 Alert System

### Alert Priority Levels

1. **🔴 Critical Alerts** (Immediate attention required)
   - Abnormal temperature
   - Abnormal heart rate
   - Jaundice detection

2. **🟠 Warning Alerts** (Monitor closely)
   - Abnormal humidity levels

### Alert Management

- Alerts appear as popup dialogs on the mobile app
- 30-second cooldown period between alerts
- Acknowledgment system to dismiss non-critical alerts
- Visual indicators on dashboard cards
- Audio buzzer activation during power failures

---

## 🛡️ Safety Features

- **Power Failure Alert** - Audible buzzer notification
- **Automatic Temperature Control** - Maintains safe thermal environment
- **Remote Monitoring** - Medical staff alerted immediately
- **Continuous Monitoring** - 24/7 real-time data collection
- **Multi-modal Alerts** - Visual + audio notifications
---
<div align="center">
    
*暁 Dawn of safer neonatal care*

</div>
