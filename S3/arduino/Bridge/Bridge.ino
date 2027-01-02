// ESP32-S3 Dev Module. UART0 is for logs, UART1 carries binary frames.
#include <Arduino.h>
#include <BLEDevice.h>
#include <InsoLink.h>
#include "src/Feedback.h"

static BLEClient *client;
static BLEScan *scanner;
static QueueHandle_t samples;
static InsoParser rx = {};
static unsigned sent, replies, lastAck;
static InsoSample lastSample;
static uint32_t report;

// The BLE stack owns data only during this callback. Queue by value, never
// save the pointer or block here waiting for the Discovery board to respond.
static void onMotion(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool notify) {
  if (notify && length == INSO_SAMPLE_SIZE)
    xQueueSend(samples, data, 0);  // bounded queue, sequence gaps reveal drops
}

static bool connectHandheld() {
  // Blocking discovery runs only while disconnected. Reuse one client and
  // release scan results after each attempt, including a failed connection.
  BLEScanResults *results = scanner->start(2, false);
  bool connected = false;
  for (int i = 0; results && i < results->getCount(); ++i) {
    BLEAdvertisedDevice device = results->getDevice(i);
    if (!device.isAdvertisingService(BLEUUID(INSO_SERVICE_UUID))) continue;
    connected = client->connect(&device);
    break;
  }
  scanner->clearResults();
  if (!connected) return false;
  // Discard cached GATT handles if the handheld was reflashed or swapped.
  client->getServices();
  BLERemoteService *service = client->getService(BLEUUID(INSO_SERVICE_UUID));
  BLERemoteCharacteristic *value =
      service ? service->getCharacteristic(BLEUUID(INSO_MOTION_UUID)) : nullptr;
  if (!value || !value->canNotify()) return false;
#if defined(CONFIG_NIMBLE_ENABLED)
  return value->subscribe(true, onMotion, true);
#else
  value->registerForNotify(onMotion);
  return true;
#endif
}

static void discovery(void *) {
  for (;;) {
    if (!client->isConnected()) {
      xQueueReset(samples);
      Serial.println("Scanning for Inso");
      if (connectHandheld()) Serial.println("Subscribed to motion");
      else if (client->isConnected()) client->disconnect();
    }
    delay(500);
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(INSO_BAUD, SERIAL_8N1, INSO_RX, INSO_TX);  // Arduino takes RX first
  samples = xQueueCreate(16, INSO_SAMPLE_SIZE);
  if (!samples) {
    Serial.println("Cannot allocate BLE sample queue");
    while (true) delay(1000);
  }
  BLEDevice::init("Inso-S3");
  scanner = BLEDevice::getScan();
  scanner->setActiveScan(true);
  client = BLEDevice::createClient();
  feedback_init();
  if (xTaskCreate(discovery, "discovery", 8192, nullptr, 1, nullptr) != pdPASS)
    Serial.println("BLE task unavailable");
}

void loop() {

  uint8_t packet[INSO_SAMPLE_SIZE], frame[INSO_FRAME_SIZE];
  if (xQueueReceive(samples, packet, pdMS_TO_TICKS(2))) {
    lastSample = inso_decode(packet);
    size_t n = inso_frame(frame, packet, sizeof packet);
    if (Serial1.write(frame, n) == n) ++sent;
  }
  // A missing return wire must not prevent transmission of the next sample.
  while (Serial1.available()) {
    int n = inso_parse(&rx, Serial1.read(), 0, packet);
    if (n == INSO_ACK_SIZE) {
      lastAck = inso_u16(packet);
      ++replies;
    } else if (n == INSO_GAME_SIZE) feedback_game(packet);
  }
  unsigned length = feedback_clock(frame);
  if (length) Serial1.write(frame, length);
  if (millis() - report >= 1000) {
    Serial.printf("sent=%u ack=%u last_ack=%u\n", sent, replies, lastAck);
    if (sent)
      Serial.printf("seq=%u a=%d,%d,%d g=%d,%d,%d held=%u\n", lastSample.sequence,
                    lastSample.accel[0], lastSample.accel[1], lastSample.accel[2],
                    lastSample.gyro[0], lastSample.gyro[1], lastSample.gyro[2], lastSample.held);
    sent = replies = 0;
    report = millis();
  }
}
