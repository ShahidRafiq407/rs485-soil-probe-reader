/*
  ESP32-S3 + JXCT 7-in-1 Soil Sensor (RS485/Modbus) + BLE
  ---------------------------------------------------------
  PlatformIO project (VS Code)

  - Sensor se data Hardware Serial (UART2) ke zariye Modbus RTU se parhta hai
  - Data ko JSON format mein BLE characteristic par NOTIFY karta hai
  - BLE mechanism standard BLEDevice.h library se hai (proven working
    Flutter app ke sath) -- NimBLE nahi.

  WIRING (ESP32-S3 <-> RS485 Module <-> Sensor):
  -----------------------------------------------
  RS485 RO  -> ESP32-S3 GPIO 18 (RX2)
  RS485 DI  -> ESP32-S3 GPIO 17 (TX2)
  RS485 DE  -> ESP32-S3 GPIO 16
  RS485 RE  -> ESP32-S3 GPIO 16  (DE aur RE dono same pin par jode hain)
  RS485 VCC -> 3.3V (5V NAHI -- ESP32-S3 GPIO 5V tolerant nahi hain)
  RS485 GND -> GND

  Sensor probes RS485 A/B se RS485 module ke A/B se connected.
  Sensor VCC ko separate 9-12V supply dena behtar hai (GND common rakhein).

  BLE PROFILE (Flutter app se match hona chahiye):
    Device name  : SoilSensor_ESP32S3
    Service UUID : 4fafc201-1fb5-459e-8fcc-c5c9c331914b
    Char UUID    : beb5483e-36e1-4688-b7f5-ea07361b26a8
    Property     : READ | NOTIFY

  LIBRARIES (platformio.ini mein declared):
    - ModbusMaster (sensor read ke liye)
    - BLEDevice.h / BLEServer.h / BLEUtils.h / BLE2902.h
      (yeh ESP32 Arduino core ka hissa hain, alag install nahi karni)
*/

#include <Arduino.h>
#include <ModbusMaster.h>

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ---------------- Modbus / UART2 Setup ----------------
#define RXD2 18   // RS485 RO -> yahan
#define TXD2 17   // RS485 DI -> yahan
#define DE_RE_PIN 16  // RS485 DE aur RE dono is pin se control honge

HardwareSerial& modbusSerial = Serial2;
ModbusMaster node;

// ---------------- BLE Setup ----------------
#define SERVICE_UUID        "12345678-1234-1234-1234-123456789abc"
#define CHARACTERISTIC_UUID "87654321-4321-4321-4321-cba987654321"
#define DEVICE_NAME          "Soil_Tester_SIM"

#define UPDATE_INTERVAL_MS  2000   // Sensor read / BLE notify period

BLEServer*         pServer         = nullptr;
BLECharacteristic* pCharacteristic = nullptr;

bool deviceConnected    = false;  // True jab tak central connected hai
bool oldDeviceConnected = false;  // connect/disconnect transitions track karne ke liye

// ---------------- BLE Server Callbacks ----------------
class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) override {
    deviceConnected = true;
    Serial.println("[BLE] Client connected.");
  }

  void onDisconnect(BLEServer* pServer) override {
    deviceConnected = false;
    Serial.println("[BLE] Client disconnected. Restarting advertising...");
  }
};

// ---------------- RS485 Direction Control ----------------
void preTransmission() {
  digitalWrite(DE_RE_PIN, HIGH); // Transmit mode
}

void postTransmission() {
  digitalWrite(DE_RE_PIN, LOW);  // Receive mode
}

void printModbusError(uint8_t errNum) {
  switch (errNum) {
    case ModbusMaster::ku8MBSuccess:            Serial.println(F("Success")); break;
    case ModbusMaster::ku8MBIllegalFunction:    Serial.println(F("Illegal Function")); break;
    case ModbusMaster::ku8MBIllegalDataAddress: Serial.println(F("Illegal Data Address")); break;
    case ModbusMaster::ku8MBIllegalDataValue:   Serial.println(F("Illegal Data Value")); break;
    case ModbusMaster::ku8MBSlaveDeviceFailure: Serial.println(F("Slave Device Failure")); break;
    case ModbusMaster::ku8MBInvalidSlaveID:     Serial.println(F("Invalid Slave ID")); break;
    case ModbusMaster::ku8MBInvalidFunction:    Serial.println(F("Invalid Function")); break;
    case ModbusMaster::ku8MBResponseTimedOut:   Serial.println(F("Timed Out (no reply)")); break;
    case ModbusMaster::ku8MBInvalidCRC:         Serial.println(F("Invalid CRC")); break;
    default:                                    Serial.println(F("Unknown")); break;
  }
}

// ---------------- initBLE() ----------------
// Yeh hubahu wahi proven mechanism hai jo working simulator code mein tha.
void initBLE() {
  BLEDevice::init(DEVICE_NAME);

  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  BLEService* pService = pServer->createService(SERVICE_UUID);

  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ |
    BLECharacteristic::PROPERTY_NOTIFY
  );

  // *** YEH SABSE ZAROORI LINE HAI ***
  // BLE2902 descriptor (0x2902) add karna mandatory hai taake client
  // (Flutter app) notifications subscribe kar sake. Pehle wale NimBLE
  // code mein yeh missing/implicit tha -- isi wajah se notify nahi aa raha tha.
  pCharacteristic->addDescriptor(new BLE2902());

  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("[BLE] Advertising as '" DEVICE_NAME "'.");
  Serial.println("[BLE] Service UUID : " SERVICE_UUID);
  Serial.println("[BLE] Char UUID    : " CHARACTERISTIC_UUID);
}

// ---------------- buildJsonPayload() ----------------
void buildJsonPayload(char* buf, size_t bufLen, float moisture, float temperature,
                       uint16_t ec, float ph, uint16_t nitrogen,
                       uint16_t phosphorus, uint16_t potassium) {
  snprintf(buf, bufLen,
    "{\"moisture\":%.1f,\"temperature\":%.1f,\"ec\":%u,\"ph\":%.1f,\"nitrogen\":%u,\"phosphorus\":%u,\"potassium\":%u}",
    moisture, temperature, ec, ph, nitrogen, phosphorus, potassium
  );
}

void buildErrorPayload(char* buf, size_t bufLen, uint8_t errCode) {
  snprintf(buf, bufLen, "{\"error\":\"sensor_timeout\",\"code\":%u}", errCode);
}

// ---------------- setup() ----------------
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("========================================");
  Serial.println("  ESP32-S3 Soil Sensor (Modbus) + BLE");
  Serial.println("========================================");

  // RS485 control pin
  pinMode(DE_RE_PIN, OUTPUT);
  digitalWrite(DE_RE_PIN, LOW);

  // UART2 for Modbus, confirmed baud rate = 4800
  modbusSerial.begin(4800, SERIAL_8N1, RXD2, TXD2);

  node.begin(1, modbusSerial); // Slave ID 1
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  initBLE();

  Serial.println("[SYS] Ready. Reading sensor every 2 s.");
  Serial.println("----------------------------------------");
}

// ---------------- loop() ----------------
void loop() {
  static unsigned long lastUpdateMs = 0;

  unsigned long now = millis();
  if (now - lastUpdateMs >= UPDATE_INTERVAL_MS) {
    lastUpdateMs = now;

    uint8_t result = node.readHoldingRegisters(0x0000, 7);
    char jsonBuf[160];

    if (result == ModbusMaster::ku8MBSuccess) {
      float moisture     = node.getResponseBuffer(0) / 10.0;
      float temperature  = node.getResponseBuffer(1) / 10.0;
      uint16_t ec         = node.getResponseBuffer(2);
      float ph            = node.getResponseBuffer(3) / 10.0;
      uint16_t nitrogen   = node.getResponseBuffer(4);
      uint16_t phosphorus = node.getResponseBuffer(5); // order tbd vs potassium
      uint16_t potassium  = node.getResponseBuffer(6); // order tbd vs phosphorus

      buildJsonPayload(jsonBuf, sizeof(jsonBuf), moisture, temperature, ec, ph,
                        nitrogen, phosphorus, potassium);

      Serial.print("[DATA] ");
      Serial.println(jsonBuf);
    }
    else {
      buildErrorPayload(jsonBuf, sizeof(jsonBuf), result);

      Serial.print("[MODBUS ERROR] Code: 0x");
      Serial.print(result, HEX);
      Serial.print(" -> ");
      printModbusError(result);
    }

    // Push to connected BLE central via NOTIFY (agar koi subscribed hai)
    if (deviceConnected) {
      pCharacteristic->setValue((uint8_t*)jsonBuf, strlen(jsonBuf));
      pCharacteristic->notify();
      Serial.println("[BLE]  Notified client.");
    } else {
      Serial.println("[BLE]  No client connected -- data BLE par nahi gaya.");
    }
  }

  // Handle BLE reconnect after disconnect (mandatory ESP32 BLE pattern)
  if (!deviceConnected && oldDeviceConnected) {
    delay(500);
    pServer->startAdvertising();
    oldDeviceConnected = deviceConnected;
    Serial.println("[BLE] Advertising restarted.");
  }

  if (deviceConnected && !oldDeviceConnected) {
    oldDeviceConnected = deviceConnected;
  }
}
