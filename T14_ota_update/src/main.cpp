#include <Arduino.h>
#include <WiFi.h>
#include <Arduino_MQTT_Client.h>
#include <ThingsBoard.h>
#include <OTA_Firmware_Update.h>
#include <Arduino_ESP32_Updater.h>
#include <Adafruit_NeoPixel.h>
#include <esp_ota_ops.h>
#include <array>

// ================= USER CONFIGURATION =================
constexpr char WIFI_SSID[] = "anhbakhoa";
constexpr char WIFI_PASS[] = "12345678";

constexpr char COREIOT_SERVER[] = "app.coreiot.io"; // Replace with your CoreIOT host if needed
constexpr uint16_t COREIOT_PORT = 1883;
constexpr char DEVICE_TOKEN[] = "xxxxxxxxxxxxxxxxxxxx";

// Firmware Identity (Must match CoreIOT OTA repository entry)
constexpr char FW_TITLE[] = "YOLO_UNO_FW";
constexpr char FW_VERSION[] = "1.0";
// ======================================================

#define LED_PIN GPIO_NUM_48
#define NEO_PIN 45
#define LED_COUNT 1

constexpr uint16_t MAX_MESSAGE_SIZE = 4096U;
constexpr uint8_t FIRMWARE_FAILURE_RETRIES = 5U;
constexpr uint16_t FIRMWARE_PACKET_SIZE = 4096U;

Adafruit_NeoPixel strip(LED_COUNT, NEO_PIN, NEO_GRB + NEO_KHZ800);
WiFiClient wifiClient;
Arduino_MQTT_Client mqttClient(wifiClient);

Arduino_ESP32_Updater updater;
OTA_Firmware_Update<> ota;
const std::array<IAPI_Implementation*, 1U> apis = { &ota };

ThingsBoard tb(mqttClient, MAX_MESSAGE_SIZE, Default_Max_Stack_Size, apis);

bool otaSubscribed = false;

void onOtaFinished(const bool& success) {
  if (success) {
    Serial.println("[OTA] Download & verification succeeded! Rebooting into new firmware...");
    delay(500);
    esp_restart();
  } else {
    Serial.println("[OTA] Firmware update failed!");
  }
}

void onOtaProgress(const uint32_t& currentChunk, const uint32_t& totalChunks) {
  Serial.printf("[OTA] Downloading chunk %lu / %lu (%.1f%%)\n",
                (unsigned long)currentChunk, (unsigned long)totalChunks,
                (currentChunk * 100.0f) / totalChunks);
}

const OTA_Update_Callback otaCallback(
  FW_TITLE,
  FW_VERSION,
  &updater,
  &onOtaFinished,
  &onOtaProgress,
  nullptr,
  FIRMWARE_FAILURE_RETRIES,
  FIRMWARE_PACKET_SIZE
);

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nWiFi connected! IP: %s\n", WiFi.localIP().toString().c_str());
}

void task_led_blinky(void *pvParameters) {
  pinMode(LED_PIN, OUTPUT);
  const TickType_t delayTicks = pdMS_TO_TICKS(150); // Change to 150 in v1.1
  while (1) {
    digitalWrite(LED_PIN, HIGH);
    vTaskDelay(delayTicks);
    digitalWrite(LED_PIN, LOW);
    vTaskDelay(delayTicks);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Start independent LED blink task
  xTaskCreate(task_led_blinky, "BlinkTask", 2048, NULL, 1, NULL);

  strip.begin();
  strip.setBrightness(40);
  // v1.0 Visual Indicator: SOLID BLUE NeoPixel (Change to (0, 255, 0) in v1.1)
  strip.setPixelColor(0, strip.Color(0, 0, 255));
  strip.show();

  const esp_partition_t* running = esp_ota_get_running_partition();
  Serial.printf("\n=== BOOTING FIRMWARE %s (Partition: %s) ===\n", FW_VERSION, running->label);

  // CRITICAL FIX: Increase underlying MQTT packet buffer to 4096 bytes for OTA
  mqttClient.set_buffer_size(MAX_MESSAGE_SIZE);

  connectWiFi();
}

void loop() {
  connectWiFi();

  if (!tb.connected()) {
    otaSubscribed = false;
    Serial.printf("Connecting to CoreIOT (%s)...\n", COREIOT_SERVER);
    if (!tb.connect(COREIOT_SERVER, DEVICE_TOKEN, COREIOT_PORT)) {
      Serial.println("CoreIOT connection failed. Retrying in 3s...");
      delay(3000);
      return;
    }
    Serial.println("Connected to CoreIOT!");
    tb.sendTelemetryData("fw_version_active", FW_VERSION);
  }

  if (!otaSubscribed) {
    Serial.println("Subscribing to CoreIOT OTA updates...");
    if (ota.Start_Firmware_Update(otaCallback)) {
      otaSubscribed = true;
      Serial.println("OTA listener active.");
    }
  }

  // v1.0 Behavior: Slow Blink on GPIO 48 (toggle every 1000 ms)
  static unsigned long lastBlink = 0;
  static bool ledState = false;
  if (millis() - lastBlink >= 150) {
    lastBlink = millis();
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);
  }

  tb.loop();
}


