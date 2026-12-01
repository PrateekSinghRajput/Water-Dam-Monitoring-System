
# ESP32 Smart Water Dam Monitoring & Spillway Gate Control System

![ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=flat-square)
![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=flat-square)
![GSM](https://img.shields.io/badge/Cellular-SIM800L%20%2F%20SIM900-orange?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-green?style=flat-square)

An IoT-enabled **Water Dam Monitoring & Spillway Gate Control System** built on the ESP32. It combines an **HC-SR04 ultrasonic sensor**, a **2-wire side float switch**, a **GSM cellular module**, a **16x2 I2C LCD**, a **buzzer**, and a **spillway gate relay** with a dark-mode local **Web Dashboard GUI** featuring a **female voice alert announcer** and **EEPROM (NVS Flash) persistence**.

---

## Key Features

* **Dual-Confirmation Safety Interlock (`AND` Logic):** Emergency alerts (GSM SMS, hardware buzzer, and dashboard voice alert) trigger **only** when the ultrasonic water level crosses the configured **Warning Threshold** *and* the **Side Float Sensor is `HIGH`**, preventing false alarms from accidental float triggers.
* **Live Animated Web Dashboard GUI:** Connects to a 2.4 GHz Wi-Fi network/mobile hotspot and serves a responsive dark-mode dashboard displaying a live dam cross-section, rising water animation, animated spillway gate, ultrasonic distance, float status, and GSM signal strength.
* **Smooth Female Voice Alert Engine:** Uses the browser's Web Speech API (`window.speechSynthesis`) paired with a dual-tone Web Audio pre-chime to announce emergency alerts loudly and clearly whenever a critical condition occurs.
* **Bidirectional GSM SMS Alerts & Control:**
  * Sends a **single-shot SMS alert** (locked until water recedes) when a critical flood event occurs.
  * Accepts remote SMS commands (`GATE ON`, `GATE OFF`, `OPEN`, `CLOSE`) to operate the spillway gate relay and replies with a confirmation SMS.
  * Polls `AT+CSQ` every 10 seconds to display live cellular signal strength (%) on both the LCD and Web GUI.
* **Non-Volatile EEPROM Storage (`Preferences`):** Saves the target alert phone number, total dam depth (cm), warning threshold (%), and spillway gate state in ESP32 flash memory so settings persist across power cycles.
* **Local 16x2 I2C LCD Readout:** Displays the dashboard IP address on boot, followed by real-time water level percentage, GSM signal strength, float switch status, and spillway gate state.

---

## Hardware Components

| Component | Quantity | Purpose |
| :--- | :---: | :--- |
| **ESP32 DevKit** | 1 | Main microcontroller, Wi-Fi web server, and NVS flash storage |
| **HC-SR04 Ultrasonic Sensor** | 1 | Measures water distance and calculates reservoir fill percentage |
| **2-Wire Float Switch** | 1 | Physical high-water confirmation sensor mounted on the dam wall |
| **SIM800L / SIM900 GSM Module** | 1 | Sends flood alert SMS and receives remote gate control commands |
| **1-Channel Relay Module (5V)** | 1 | Controls the spillway gate actuator/motor |
| **16x2 LCD with I2C Backpack** | 1 | Local status display (`0x27` or `0x3F`) |
| **Active Buzzer** | 1 | Local audible alarm during critical alerts |
| **4V / 2A Power Supply** | 1 | Dedicated power rail for the GSM module (share common GND with ESP32) |

---

## Pinout & Wiring

| Component | Module Pin | ESP32 GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **HC-SR04** | `TRIG` | `GPIO 26` | Output trigger pulse |
| **HC-SR04** | `ECHO` | `GPIO 27` | Use a voltage divider (1kΩ + 2kΩ) to step 5V down to 3.3V |
| **Float Sensor** | `Wire 1 / Wire 2` | `GPIO 25` / `GND` | Uses internal `INPUT_PULLUP` (Active `HIGH` when lifted) |
| **Buzzer** | `Positive (+)` | `GPIO 14` | Pulsing alarm during critical state |
| **Gate Relay** | `IN` | `GPIO 33` | Active `LOW` by default (`RELAY_ACTIVE_LOW = true`) |
| **16x2 I2C LCD** | `SDA / SCL` | `GPIO 21` / `GPIO 22` | Standard ESP32 I2C bus |
| **GSM Module** | `TXD / RXD` | `GPIO 16 (RX2)` / `GPIO 17 (TX2)` | Cross-wired (GSM TX → ESP32 RX2, GSM RX → ESP32 TX2) |

<img width="945" height="593" alt="Circuit Diagram" src="https://github.com/user-attachments/assets/72057a7c-1005-48e7-932f-ff65d41bb89a" />

---

## Dual-Sensor Safety Interlock Logic

| Ultrasonic Water Level | Side Float Switch | System State | SMS / Buzzer / Voice Alert |
| :--- | :--- | :--- | :--- |
| **Below Threshold** (`< 80%`) | `LOW` (Safe) | `SYSTEM SAFE` | Off |
| **Below Threshold** (`< 80%`) | `HIGH` (Lifted) | `WAITING LVL` (Blocked) | **Off** (False alarm prevented) |
| **Above Threshold** (`>= 80%`) | `LOW` (Safe) | `THRESHOLD CROSSED` | Off (Waiting for float confirmation) |
| **Above Threshold** (`>= 80%`) | `HIGH` (Lifted) | **`CRITICAL ALERT!`** | **Active** (1x SMS + Buzzer + Voice) |

---

## GSM SMS Remote Commands

Send any of the following SMS commands (case-insensitive) to the SIM card inserted in the GSM module:

| SMS Command | Action |
| :--- | :--- |
| `GATE ON` / `GATE OPEN` / `#OPEN` | Opens the spillway gate relay, updates LCD & Web GUI, saves state to EEPROM, and replies with status SMS |
| `GATE OFF` / `GATE CLOSE` / `#CLOSE` | Closes the spillway gate relay, updates LCD & Web GUI, saves state to EEPROM, and replies with status SMS |

<img width="585" height="1266" alt="12" src="https://github.com/user-attachments/assets/79371671-d0b7-4cef-b29c-98f075494783" />

<img width="585" height="1266" alt="13" src="https://github.com/user-attachments/assets/f778ed1e-9017-491d-9ef1-8987c974c6f0" />

---

## Software Setup & Installation

1. **Install Required Libraries** in Arduino IDE:
   * `LiquidCrystal_I2C` (by Frank de Brabander)
   * Built-in ESP32 Core libraries: `WiFi.h`, `WebServer.h`, `Preferences.h`, `Wire.h`
2. **Clone the Repository:**
   ```bash
   git clone [https://github.com/PrateekSinghRajput/ESP32-Water-Dam-Monitoring-System.git](https://github.com/PrateekSinghRajput/ESP32-Water-Dam-Monitoring-System.git)
   ```
3. **Configure Wi-Fi Credentials:**
   Open the `.ino` file and update your 2.4 GHz Wi-Fi or mobile hotspot credentials:
   ```cpp
   const char* WIFI_SSID = "YOUR_HOTSPOT_NAME";
   const char* WIFI_PASS = "YOUR_HOTSPOT_PASSWORD";
   ```
4. **Upload to ESP32:**
   Select **ESP32 Dev Module** in Arduino IDE, choose the correct COM port, and upload.
5. **Access the Web Dashboard:**
   * Power on the system; the 16x2 LCD will display the assigned IP address (e.g., `192.168.43.128`) for 4 seconds.
   * Open that IP address in a browser on any phone or laptop connected to the same network.
   * Tap **Activate Voice** once in the dashboard header to unlock browser speech synthesis, then configure and save your alert phone number, dam depth, and threshold to EEPROM.

---

## Local REST API Endpoints

| Endpoint | Method | Description |
| :--- | :---: | :--- |
| `/` | `GET` | Serves the embedded HTML/CSS/JS Web Dashboard GUI |
| `/api/status` | `GET` | Returns live JSON telemetry (`level`, `distance`, `threshCrossed`, `floatTrig`, `critical`, `gateOpen`, `smsSent`, `csq`, `gsmPct`, `phone`, `depth`, `threshold`) |
| `/api/gate` | `POST` | Toggles the spillway gate relay (`state=1` for OPEN, `state=0` for CLOSED) |
| `/api/settings` | `POST` | Updates and saves `phone`, `depth`, and `threshold` to ESP32 NVS Flash EEPROM |

---

## Author

**Prateek Rajput** — [JustDoElectronics](https://justdoelectronics.com)  
GitHub: [@PrateekSinghRajput](https://github.com/PrateekSinghRajput)

## License

This project is open-source and available under the [MIT License](LICENSE).


<img width="1365" height="768" alt="1" src="https://github.com/user-attachments/assets/7e5b6790-1b12-4acf-8b7b-0eb6e5b851d4" />






