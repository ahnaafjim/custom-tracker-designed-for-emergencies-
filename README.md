# Custom 4G/GPS/IMU/BARO Emergency Tracker

A compact (`34 × 47 mm`), low-cost, **personal emergency and telemetry tracker** built around a **ESP32-WROOM-32E**, **A7670E-FASE 4G LTE Cat-1** cellular modem, **ATGM336H-5N31** GNSS/GPS receiver, a **6-axis IMU**, and lastly a **BMP580 barometer**.

Designed to cost the same as or less than a standard tracker you can buy from the market while packing far more functionality, this device works without a phone(after being set up) as long as its Nano SIM has cellular coverage, streaming live data to a custom backend server and companion mobile app.(not developed yet but that's the idea in the future)

## Project Gallery

| PCB 3D Render (Top) | PCB 3D Render (Bottom) |
| :---: | :---: |
| ![PCB Top View](images/front3d.PNG) | ![PCB Bottom View](images/back3d.PNG) |

| Schematic Overview | Circuit Overview(Front) | Circuit Overview(back) |
| :---: | :---: | :---: |
| ![Schematic](images/schematic.PNG) | ![Overview front](images/front.PNG) | ![Overview back](images/back.PNG) |

## Project Status & Software Scope

> **Current Stage — Hardware Prototype & test Firmware Only:** No companion mobile app or backend server has been developed yet.

* **Mock / Bring-Up Firmware:** At this stage, the board would be running standalone test firmware over USB Serial to verify the power rails, I2C sensors (`LSM6DS3TR-C` and `BMP580`), GPS NMEA output (`ATGM336H`), and 4G LTE modem AT communication (`A7670E`).
* **Companion App & Backend (Planned Concept):** The mobile app, live tracking server, SOS alert dispatch, and Wi-Fi recovery features described below represent the **intended software architecture and future roadmap**, to be integrated later once the hardware and idea is confirmed to work.

## Use Cases & How It Works

This hardware is engineered as a small **personal safety and emergency response device** intended to be backed by a custom server and companion app:

* **Standalone 4G Tracking (No Phone Required):** Connects directly to mobile networks via an onboard Nano SIM (`U4`) and LTE Cat-1 modem (`U3`), periodically sending real-time GPS coordinates (`U6`) to the server and mobile app even if the user doesn't have their phone.
* **Fall & Elevation / Stair Detection:** Combines the IMU (`LSM6DS3TR-C`) and barometer (`BMP580`) to detect sudden falls, impacts, or vertical movement (such as going up a flight of stairs inside a building).
* **Emergency SOS Button:** It's got a programmable emergency switch which can be triggered in a critical situation (such as abduction or medical distress), pressing the button immediately sends an alerts and live location updates and acceleration data to emergency contacts programmed in the companion app.
* **Long-Range Wi-Fi Recovery Mode (Instead of Bluetooth):** Unlike standard trackers some of which short-range Bluetooth for locally detecting the device, this device uses the ESP32's Wi-Fi for local recovery. If the tracker loses cellular signal (e.g. in a basement, garage, dead zone or some mountain), family members can travel to the last known GPS coordinates and connect directly to the tracker over Wi-Fi through the app giving much greater range than Bluetooth to immediately download its buffered telemetry and pinpoint the device.
* **Ultra-Affordable Design:** Built from widely available, low-cost SMD components to keep BOM and fabrication costs at or below typical single-purpose commercial trackers.

### Typical Operational Workflow (What Iam targetting at this stage)

1. **Deployment & Setup:** Insert a data-enabled Nano SIM into `U4`, connect external 4G (`RF2`) and active GPS (`RF1`) IPEX antennas, plug in a 2S LiPo battery (`7.4V–8.4V`) at `CN1` later on i'll make sure the mobile app will be able to configure emergency contacts.
3. **Low-Power Standby:** When not in use, the ESP32 shuts down the GPS (`IO32`) and 4G modem (`IO4`), entering deep sleep to maximize battery life.
4. **Event / Emergency Wake-Up:** A fall or sudden motion (`LSM6DS3TR-C` on RTC pins `IO25`/`IO33`), an elevation change (`BMP580` on `IO13`), or an SOS button press wakes the ESP32 immediately.
5. **Telemetry & 4G Uplink:** The ESP32 acquires a 3D GPS fix (`ATGM336H`), reads IMU/barometer data over I2C, boots the `A7670E` via `IO4` (`PWRKEY`), and pushes the payload and emergency alerts to the server over 4G LTE.
6. **Offline Wi-Fi Fallback:** If cellular coverage is unavailable, the tracker logs its latest sensor/location data and enables its local Wi-Fi recovery hotspot so responders or family members at the last known location can connect via the app and retrieve all data.

## Key Features

* **Microcontroller:** `ESP32-WROOM-32E (4MB)` with onboard Wi-Fi/BLE and manual USB-C programming (`CH340E` + `KEY1`/`KEY2` reset/boot buttons).
* **4G Cellular Connectivity:** `SIMCom A7670E-FASE` (LTE Cat-1, 1.8V logic) paired with a push-pull Nano SIM slot (`TL6P H1.35`), full 1.8V $\leftrightarrow$ 3.3V hardware level shifting, and an IPEX/U.FL connector (`RF2`) with a $\pi$-matching network(hopefully lol).
* **GNSS / GPS:** `ATGM336H-5N31` with an active antenna bias-tee (`100pF` / `33nH` / `10Ω`) feeding an IPEX/U.FL connector (`RF1`) and a dedicated `1PPS` lock LED.
* **Onboard Telemetry Sensors:**
  * `LSM6DS3TR-C` — 6-Axis IMU (accelerometer + gyroscope) with hardware interrupts routed to ESP32 RTC GPIOs for deep-sleep motion and fall wake-up.
  * `BMP580` — High-precision digital barometric pressure sensor for stair/floor-level elevation tracking with an RTC-capable interrupt.
* **Dual-Input Power Architecture:** Seamless Schottky diode-OR switching between 5V USB-C (`VBUS`) and a 2S LiPo battery (`7.4V–8.4V`), stepped down to a high-current `+4.0V` cellular rail and a low-noise `+3.3V` logic rail.
* **Visual Diagnostics:** Six dedicated SMD status LEDs covering both power rails, ESP32 programmable status, GPS `1PPS` fix, and 4G `STATUS` / `NETLIGHT` indicators.

## Hardware Architecture & Bill of Materials (Key ICs)

| Designator | Part Number | Description | Package |
| :--- | :--- | :--- | :--- |
| **U1** | `ESP32-WROOM-32E (4MB)` | Main Dual-Core Wi-Fi/BLE MCU | Module |
| **U2** | `LSM6DS3TR-C` | 6-Axis IMU (I2C) | LGA-14 |
| **U3** | `A7670E-FASE` | LTE Cat-1 Cellular Modem (1.8V Logic) | LGA-124 |
| **U4** | `NANO SIM TL6P H1.35` | 6-Pin Push-Pull Nano SIM Holder | SMD |
| **U5** | `BMP580` | Digital Barometric Pressure Sensor (I2C) | LGA-10 |
| **U6** | `ATGM336H-5N31` | GNSS / GPS Receiver Module | SMD |
| **U7** | `CH340E` | USB-to-UART Bridge | MSOP-10 |
| **U8** | `AP2112K-3.3TRG1` | 600mA Low-Dropout 3.3V Regulator | SOT-23-5 |
| **U9** | `B0520W` | Schottky Diode (UART0 Level Shift) | SOD-123 |
| **U10** | `TPS54302DDCR` | 4.5V–28V, 3A Synchronous Buck Converter | SOT-23-6 |
| **U12** | `CYA0630-6.8UH` | 6.8µH Power Inductor | SMD |
| **Q1–Q4, Q6** | `AO3400A` | Low-$V_{GS(th)}$ N-Channel MOSFET (~0.8V threshold) | SOT-23-3 |
| **D1, D2** | `SS34` | 3A Schottky Power OR-ing Diodes | SMA |
| **USB1** | `USBC1-AF-046` | 16-Pin USB Type-C Receptacle | SMD |
| **CN1** | `B2B-XH-A (LF)(SN)` | 2-Pin JST-XH 2S LiPo Battery Header | Through-Hole |
| **RF1, RF2** | `Yuandi RF-003` | IPEX / U.FL Antenna Connectors (GPS & 4G) | SMD |

## Power System Design

1. **Dual Diode-OR Input (`VIN`):**
   * **USB-C (`USB1`):** 5V `VBUS` (with `5.1kΩ` CC1/CC2 pull-downs `R2`/`R3`) feeds `CH340E` and passes through `D2` (`SS34`) into `U10` `VIN`.
   * **2S LiPo (`CN1`):** `7.4V–8.4V` battery input passes through `D1` (`SS34`) into `U10` `VIN`, isolating the battery from USB and protecting `CH340E` from over-voltage.
2. **Primary `+4.0V` Cellular Rail (`U10` `TPS54302DDCR`):**
   * Configured with feedback resistors `R9` (`100kΩ`, 1%) and `R10` (`17.4kΩ`, 1%) for a nominal output of:
     $$V_{OUT} = 0.596\text{V} \times \left(1 + \frac{100\text{k}\Omega}{17.4\text{k}\Omega}\right) \approx 4.02\text{V}$$
   * Heavily decoupled (`100µF` tantalum `C17` + `22µF` ceramics `C23`/`C24` + `0.1µF` + `33pF`) to absorb 2A LTE transmit current spikes without brownouts.
3. **Secondary `+3.3V` Logic Rail (`U8` `AP2112K-3.3TRG1`):**
   * Steps `+4.0V` down to a clean, low-ripple `+3.3V` rail for the ESP32, GPS, IMU, and Barometer, with `EN` tied to `VIN` for automatic startup.

## ESP32 (`U1`) Pinout & Subsystem Mapping

| ESP32 Pin | Function / Net | Connected Subsystem | Notes |
| :--- | :--- | :--- | :--- |
| **IO2** (Pin 24) | User Status LED | `LED4` (`330Ω` `R25`) | Programmable firmware indicator |
| **IO4** (Pin 26) | 4G `PWRKEY` | `Q2` (`AO3400A`) $\rightarrow$ `U3` Pin 1 | Drive `HIGH` for ~1.5s to boot/toggle modem |
| **IO13** (Pin 16) | Barometer INT | `U5` (`BMP580`) Pin 7 | RTC-capable (`RTC_GPIO14`) |
| **IO16** (Pin 27) | `UART2_RX` | `Q3` (`AO3400A`) $\leftarrow$ `U3` Pin 9 (`TXD`) | 1.8V $\rightarrow$ 3.3V MOSFET level shifted |
| **IO17** (Pin 28) | `UART2_TX` | `R17`/`R15` (`4.7kΩ`/`4.7kΩ`) $\rightarrow$ `U3` Pin 10 (`RXD`) | 3.3V $\rightarrow$ 1.65V voltage divider |
| **IO21** (Pin 33) | `I2C_SDA` | `U2` (`LSM6DS3TR-C`) & `U5` (`BMP580`) | `4.7kΩ` pull-up (`R7`) to `+3.3V` |
| **IO22** (Pin 36) | `I2C_SCL` | `U2` (`LSM6DS3TR-C`) & `U5` (`BMP580`) | `4.7kΩ` pull-up (`R6`) to `+3.3V` |
| **IO25** (Pin 10) | IMU `INT1` | `U2` (`LSM6DS3TR-C`) Pin 4 | RTC-capable (`RTC_GPIO6`) for deep-sleep wake |
| **IO26** (Pin 11) | GPS `RXD` | `U6` (`ATGM336H`) `RXD` | UART1 TX from ESP32 |
| **IO27** (Pin 12) | GPS `1PPS` | `U6` (`ATGM336H`) Pin 4 + `LED5` | 1 Hz pulse on 3D satellite lock |
| **IO32** (Pin 8) | GPS `ON/OFF` | `U6` (`ATGM336H`) `ON/OFF` | Active-low shutdown control |
| **IO33** (Pin 9) | IMU `INT2` | `U2` (`LSM6DS3TR-C`) Pin 9 | RTC-capable (`RTC_GPIO8`) for deep-sleep wake |
| **IO34** (Pin 6) | 4G `STATUS` | `Q6` Drain (`R21` `10kΩ` pull-up) + `LED6` | **Inverted 3.3V logic:** `LOW` = Modem ON, `HIGH` = OFF |
| **IO35** (Pin 7) | GPS `TXD` | `U6` (`ATGM336H`) `TXD` | UART1 RX to ESP32 (input-only pin) |
| **RXD0 / TXD0** | `UART0` | `U7` (`CH340E`) via `U9` & `Q1` | USB-C flashing & serial monitor |

## Status LED Reference

| LED | Rail / Signal | Behavior |
| :--- | :--- | :--- |
| **LED1** | A7670E `NETLIGHT` | Fast blink: searching for 4G; Slow blink: registered; Rapid flicker: data transfer |
| **LED2** | `+4.0V` Rail | Solid ON when buck converter is active |
| **LED3** | `+3.3V` Rail | Solid ON when LDO regulator is active |
| **LED4** | ESP32 `IO2` | Programmable general-purpose status LED |
| **LED5** | GPS `1PPS` | Blinks at 1 Hz when `ATGM336H` acquires a 3D satellite lock |
| **LED6** | A7670E `STATUS` | Solid ON when the 4G modem has booted and is ready for AT commands |

## Programming & Hardware Bring-Up Notes

* **Flashing Firmware:** Hold `KEY2` (`IO0`), press and release `KEY1` (`EN`), then release `KEY2` to put the ESP32 into UART download mode via USB-C (`CH340E`).
* **I2C Addresses:** `LSM6DS3TR-C` (`SA0` tied to `GND`) = `0x6A`; `BMP580` (`SDO` tied to `GND`) = `0x46`.
* **4G Modem Power Sequencing:** Keep `IO17` (`UART2_TX`) set `LOW` or high-impedance while the A7670E is powered off to avoid back-feeding `RXD`. Pulse `IO4` (`PWRKEY`) `HIGH` for ~1.5 seconds to boot the modem, then poll `digitalRead(34) == LOW` to confirm boot completion.
* **Power Supply Testing:** Because the A7670E can draw brief 2A transmit spikes, power the board via a $\ge 2\text{A}$ USB-C source or a 2S LiPo pack during cellular registration tests.
