# RS-485 Soil Probe Reader

ESP32-S3 firmware that polls a multiparameter soil probe over RS-485 and sends the readings to a nearby device over Bluetooth Low Energy.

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
