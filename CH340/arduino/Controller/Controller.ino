// ESP32 Dev Module with a CH340 USB bridge. Add the local InsoLink library.
#include <Arduino.h>
#include <Wire.h>
#include <BLEDevice.h>
#include <BLE2902.h>
#include <InsoMotion.h>

static BLEServer *server;
static BLECharacteristic *motion;
static BLE2902 *subscription;
static InsoController controller = {};
static uint8_t address;
static uint32_t nextSample;

static bool readRegisters(uint8_t reg, uint8_t *out, size_t count) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  // Repeated START keeps register selection and burst read in one transaction.
  if (Wire.endTransmission(false) || Wire.requestFrom(address, count) != count) return false;
  for (size_t i = 0; i < count; ++i) out[i] = Wire.read();
  return true;
}

static bool writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool configureImu() {
  for (address = 0x68; address <= 0x69; ++address) {
    uint8_t id;
    if (!readRegisters(MPU_WHO_AM_I, &id, 1) || id != MPU_ID) continue;
    if (!writeRegister(MPU_POWER, 1)) return false;
    delay(100);
    for (const auto &setting : inso_settings)
      if (!writeRegister(setting[0], setting[1])) return false;
    Serial.printf("MPU-6500 at 0x%02x\n", address);
    return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(INSO_CLICK_PIN, INPUT_PULLUP);
  pinMode(INSO_RECENTER_PIN, INPUT_PULLUP);
  Wire.begin(INSO_SDA, INSO_SCL, INSO_I2C_HZ);
  Wire.setTimeOut(30);

  BLEDevice::init("Inso");
  server = BLEDevice::createServer();
  server->advertiseOnDisconnect(true);
  BLEService *service = server->createService(INSO_SERVICE_UUID);
  motion = service->createCharacteristic(INSO_MOTION_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  // Classic ESP32 uses Bluedroid. Its client configuration descriptor is explicit.
  subscription = new BLE2902();
  motion->addDescriptor(subscription);
  service->start();
  BLEAdvertising *ad = BLEDevice::getAdvertising();
  ad->addServiceUUID(INSO_SERVICE_UUID);
  ad->setScanResponse(true);  // keep the service UUID in the primary advertisement
  BLEDevice::startAdvertising();
}

void loop() {
  if (!address) {
    if (!configureImu()) {
      Serial.println("Check SDA/SCL, power and WHO_AM_I (expected 0x70)");
      address = 0;
      delay(1000);
      return;
    }
    nextSample = millis() + INSO_PERIOD_MS;
  }
  // Maintain the sampling period across millis() wrap. Skip missed periods.
  uint32_t now = millis();
  if ((int32_t)(now - nextSample) < 0) {
    delay(1);
    return;
  }
  nextSample += INSO_PERIOD_MS;
  if ((int32_t)(now - nextSample) >= 0) nextSample = now + INSO_PERIOD_MS;

  uint8_t burst[INSO_BURST_SIZE], packet[INSO_SAMPLE_SIZE];
  if (!readRegisters(MPU_DATA, burst, sizeof burst)) {
    address = 0;  // probe again, never notify a partial sample
    return;
  }
  now = millis();
  uint8_t down = inso_buttons(digitalRead(INSO_CLICK_PIN), digitalRead(INSO_RECENTER_PIN));
  inso_pack(&controller, now, down, burst, packet);
  bool sending = server->getConnectedCount() && subscription->getNotifications();
  if (sending) {
    motion->setValue(packet, sizeof packet);
    motion->notify();
  }
  if (controller.sequence % 100 == 0)
    Serial.printf("seq=%u az=%d held=%u notify=%d\n", inso_u16(packet),
                  inso_axis(packet + 10), controller.held, sending);
}
