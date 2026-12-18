# RS-485 Soil Probe Reader

ESP32-S3 firmware that polls a multiparameter soil probe over RS-485 and sends the readings to a nearby device over Bluetooth Low Energy.

**Full build guide:** wiring, parts list, firmware notes and bench photos are in the [complete RS-485 Soil Probe Reader guide on SMB Robotics](https://smbrobotic.com/robotics-build-guides/rs-485-soil-probe-reader/).

**Stage** · Firmware prototype

## System overview

```mermaid
flowchart TD
    n0["Multiparameter soil probe"] --> n1["RS-485 Modbus RTU"]
    n1["RS-485 Modbus RTU"] --> n2["ESP32-S3 measurement handling"]
    n2["ESP32-S3 measurement handling"] --> n3["Bluetooth LE notifications"]
```

## Project notes

- Modbus RTU handles probe communication.
- The controller formats measurement values and forwards them through BLE notifications.

## Components

| Component | Use | Verified model or detail |
| --- | --- | --- |
| ESP32-S3 DevKitC-1 | Polls the probe and exposes BLE notifications | PlatformIO esp32-s3-devkitc-1 target |
| JXCT 7-in-1 soil probe | Provides multiparameter soil readings | Modbus RTU device |
| Half-duplex RS-485 transceiver | Connects UART2 to the probe bus | Direction controlled with a GPIO |
| Bluetooth Low Energy client | Receives formatted readings | Notification subscriber |

## Pin assignments

| Board | Signal | Pin | Notes |
| --- | --- | --- | --- |
| ESP32-S3 DevKitC-1 | UART2 receive | GPIO18 | Controller-side RS-485 transceiver logic. |
| ESP32-S3 DevKitC-1 | UART2 transmit | GPIO17 | Controller-side RS-485 transceiver logic. |
| ESP32-S3 DevKitC-1 | RS-485 direction control | GPIO16 | Firmware drives the transceiver DE/RE direction line. |

## Setup and verification

1. Build the ESP32-S3 PlatformIO project and identify the probe revision used for testing.
2. Use the controller serial output to verify that the probe responds before opening the BLE interface.
3. Subscribe to the BLE measurement notifications and compare the result with the serial reading.

## Configuration notes

- Pin source: src/main.cpp, SHA-256 prefix bb2cb58e4b98. UART2 is initialized at 4800 baud, 8N1 in this firmware revision.

## Source files

- [source/firmware/platformio.ini](source/firmware/platformio.ini)
- [source/firmware/src/main.cpp](source/firmware/src/main.cpp)
- [source/platformio.ini](source/platformio.ini)
- [source/src/main.cpp](source/src/main.cpp)

## Release notes

- The supplied firmware polls the Modbus soil probe and exposes the values over BLE. Start by checking the returned measurement keys on a nearby BLE client.

## Project images

![Original bench footage showing the soil probe in a test sample.](assets/images/soil-probe-test.webp)
*Original bench footage showing the soil probe in a test sample.*

## Built by SMB Robotics

This project was built and tested by [SMB Robotics](https://smbrobotic.com/), an engineering team in Pakistan. Browse more open builds in our [ESP32 project ideas we have actually built](https://smbrobotic.com/esp32-project-ideas/). Need a custom version? See our [custom robotics services](https://smbrobotic.com/custom-robotics-services/) and [custom PCB design services](https://smbrobotic.com/custom-pcb-design-services/).
