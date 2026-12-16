#include <Arduino.h>
#include <Wire.h>
#include <NimBLEDevice.h>

#define SDA_PIN 11
#define SCL_PIN 12

static NimBLECharacteristic *chT, *chH;

bool readDHT20(float &t, float &h) {
  Wire.beginTransmission(0x38);
  Wire.write(0xAC); Wire.write(0x33); Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  delay(100);
  if (Wire.requestFrom(0x38, 7) != 7) return false;
  uint8_t b[7];
  for (int i = 0; i < 7; i++) b[i] = Wire.read();
  uint32_t rh = ((uint32_t)b[1] << 12) | ((uint32_t)b[2] << 4) | (b[3] >> 4);
  uint32_t rt = ((uint32_t)(b[3] & 0x0F) << 16) | ((uint32_t)b[4] << 8) | b[5];
  h = rh * 100.0f / 1048576.0f;
  t = rt * 200.0f / 1048576.0f - 50.0f;
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Wire.begin(SDA_PIN, SCL_PIN);

  NimBLEDevice::init("BTL_DHT20");
  NimBLEServer *srv = NimBLEDevice::createServer();
  NimBLEService *svc = srv->createService((uint16_t)0x181A);   // Environmental Sensing
  chT = svc->createCharacteristic((uint16_t)0x2A6E, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY); // Temperature, sint16 x0.01 C
  chH = svc->createCharacteristic((uint16_t)0x2A6F, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY); // Humidity, uint16 x0.01 %
  svc->start();

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID((uint16_t)0x181A);
  adv->enableScanResponse(true);
  adv->setName("BTL_DHT20");
  bool ok = adv->start();
  Serial.println(ok ? "BLE advertising as BTL_DHT20" : "BLE advertising FAILED");
}

void loop() {
  float t, h;
  if (readDHT20(t, h)) {
    int16_t tv = (int16_t)(t * 100);
    uint16_t hv = (uint16_t)(h * 100);
    chT->setValue((uint8_t *)&tv, 2);
    chH->setValue((uint8_t *)&hv, 2);
    chT->notify();
    chH->notify();
    Serial.printf("T=%.2f C  H=%.2f %%\n", t, h);
  } else {
    Serial.println("DHT20 read failed");
  }
  delay(2000);
}
