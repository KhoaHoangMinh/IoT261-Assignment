#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>

// ==========================================
// 1. CẤU HÌNH WI-FI & MQTT
// ==========================================
// Wi-Fi do ESP32 tự phát cho T07
const char* ap_ssid = "ESP32_T07_AP";
const char* ap_pass = "12345678";

// Wi-Fi Hotspot để nối Node-RED (T08/T10)
const char* sta_ssid = "TEN_WIFI_HOTSPOT";
const char* sta_pass = "MAT_KHAU_HOTSPOT";
const char* mqtt_server = "172.20.10.13";
const int mqtt_port = 1883;

#define PIN_BOM 2   // Đổi thành 6 (D3) hoặc 8 (D5) nếu cắm Relay vào cổng trắng Yolo:UNO

WebServer server(80);
WiFiClient espClient;
PubSubClient client(espClient);

// Biến lưu trạng thái chung cho cả Web T07 và MQTT
float currentTemp = 28.0;
float currentHumi = 65.0;
bool relayState = false;

unsigned long lastSensorMs = 0;
unsigned long lastMqttTryMs = 0;

// ==========================================
// 2. GIAO DIỆN WEB T07 (NHÚNG TRỰC TIẾP VÀO BOARD)
// ==========================================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='vi'>
<head>
  <meta charset='UTF-8'>
  <meta name='viewport' content='width=device-width, initial-scale=1.0'>
  <title>ESP32 On-Device Web (T07)</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: 'Segoe UI', Arial, sans-serif;
      background: #0f172a;
      color: #f8fafc;
      min-height: 100vh;
      display: flex;
      align-items: center;
      justify-content: center;
      padding: 20px;
    }
    .card {
      background: linear-gradient(145deg, #1e293b, #0f172a);
      border: 1px solid #334155;
      border-radius: 22px;
      padding: 28px;
      width: 100%;
      max-width: 440px;
      box-shadow: 0 20px 45px rgba(0,0,0,0.45);
      text-align: center;
    }
    .badge-top {
      display: inline-block;
      font-size: 0.78rem;
      background: rgba(56, 189, 248, 0.15);
      color: #38bdf8;
      border: 1px solid rgba(56, 189, 248, 0.35);
      padding: 4px 12px;
      border-radius: 999px;
      margin-bottom: 12px;
      font-weight: 600;
    }
    h1 { font-size: 1.5rem; margin-bottom: 20px; color: #fff; }
    .grid { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; margin-bottom: 18px; }
    .box {
      background: rgba(30, 41, 59, 0.85);
      border: 1px solid #334155;
      border-radius: 16px;
      padding: 18px 12px;
    }
    .label { font-size: 0.86rem; color: #94a3b8; margin-bottom: 8px; }
    .value { font-size: 2rem; font-weight: 700; color: #38bdf8; }
    .unit { font-size: 0.95rem; font-weight: 500; color: #cbd5e1; }
    .relay-box {
      background: rgba(30, 41, 59, 0.85);
      border: 1px solid #334155;
      border-radius: 16px;
      padding: 18px;
      margin-bottom: 14px;
    }
    .relay-btn {
      width: 100%;
      padding: 14px 20px;
      border: none;
      border-radius: 14px;
      font-size: 1rem;
      font-weight: 700;
      cursor: pointer;
      transition: all 0.25s;
      background: #334155;
      color: #e2e8f0;
    }
    .relay-btn.on {
      background: linear-gradient(135deg, #10b981, #059669);
      color: #fff;
      box-shadow: 0 0 18px rgba(16, 185, 129, 0.4);
    }
    .footer { font-size: 0.78rem; color: #64748b; }
  </style>
</head>
<body>
  <div class='card'>
    <div class='badge-top'>ESP32 On-Device Web Server (T07)</div>
    <h1>Giám sát & Điều khiển</h1>

    <div class='grid'>
      <div class='box'>
        <div class='label'>🌡️ Nhiệt độ</div>
        <div class='value'><span id='temp'>--</span> <span class='unit'>°C</span></div>
      </div>
      <div class='box'>
        <div class='label'>💧 Độ ẩm</div>
        <div class='value'><span id='hum'>--</span> <span class='unit'>%</span></div>
      </div>
    </div>

    <div class='relay-box'>
      <div class='label'>⚡ Điều khiển Relay / Máy bơm</div>
      <button id='relayBtn' class='relay-btn' onclick='toggleRelay()'>RELAY: ĐANG TẮT</button>
    </div>
    <div class='footer' id='updated'>Cập nhật: --:--:--</div>
  </div>

  <script>
    function renderRelay(isOn) {
      const btn = document.getElementById('relayBtn');
      btn.className = isOn ? 'relay-btn on' : 'relay-btn';
      btn.innerText = isOn ? 'RELAY: ĐANG BẬT (Bấm để TẮT)' : 'RELAY: ĐANG TẮT (Bấm để BẬT)';
    }

    function toggleRelay() {
      fetch('/api/relay')
        .then(r => r.json())
        .then(d => renderRelay(d.relay))
        .catch(() => {});
    }

    function updateSensors() {
      fetch('/api/sensors')
        .then(r => r.json())
        .then(d => {
          document.getElementById('temp').innerText = Number(d.temp).toFixed(1);
          document.getElementById('hum').innerText = Number(d.hum).toFixed(1);
          renderRelay(Boolean(d.relay));
          document.getElementById('updated').innerText = 'Cập nhật: ' + new Date().toLocaleTimeString();
        })
        .catch(() => {});
    }

    updateSensors();
    setInterval(updateSensors, 2000);
  </script>
</body>
</html>
)rawliteral";

// ==========================================
// 3. CÁC ROUTE CỦA WEB SERVER T07
// ==========================================
void setRelay(bool state) {
  relayState = state;
  digitalWrite(PIN_BOM, relayState ? HIGH : LOW);
  Serial.println(relayState ? "-> RELAY: BẬT" : "-> RELAY: TẮT");
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleSensors() {
  String json = "{\"temp\":" + String(currentTemp, 1) +
                ",\"hum\":" + String(currentHumi, 1) +
                ",\"relay\":" + String(relayState ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

void handleRelay() {
  setRelay(!relayState);
  String json = "{\"relay\":" + String(relayState ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

// ==========================================
// 4. MQTT CALLBACK (NHẬN LỆNH TỪ NODE-RED / COREIOT)
// ==========================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  if (message == "BẬT") setRelay(true);
  else if (message == "TẮT") setRelay(false);
}

void tryReconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttTryMs < 5000) return;
  lastMqttTryMs = millis();

  String clientId = "ESP32-Client-" + String(random(0xffff), HEX);
  if (client.connect(clientId.c_str())) {
    Serial.println("MQTT kết nối thành công!");
    client.subscribe("control/pump");
  }
}

// ==========================================
// 5. SETUP & LOOP
// ==========================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOM, OUTPUT);
  digitalWrite(PIN_BOM, LOW);

  // Chạy song song AP (cho T07) và STA (cho T08/T10)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ap_ssid, ap_pass);
  Serial.print("AP Wi-Fi đã phát: ");
  Serial.println(ap_ssid);
  Serial.print("Truy cập Web T07 tại: http://");
  Serial.println(WiFi.softAPIP()); // Mặc định là 192.168.4.1

  // Bắt đầu nối Hotspot chạy nền (không chặn setup)
  WiFi.begin(sta_ssid, sta_pass);

  // Khởi động Web Server T07
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/sensors", HTTP_GET, handleSensors);
  server.on("/api/relay", HTTP_GET, handleRelay);
  server.begin();

  // Cấu hình MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);
}

void loop() {
  // Luôn phục vụ Web Server T07 trước tiên
  server.handleClient();

  // Duy trì MQTT chạy nền (không làm treo Web T07)
  if (!client.connected()) {
    tryReconnectMQTT();
  } else {
    client.loop();
  }

  // Cập nhật cảm biến mỗi 5 giây
  unsigned long now = millis();
  if (now - lastSensorMs > 5000) {
    lastSensorMs = now;
    currentTemp = random(250, 350) / 10.0;
    currentHumi = random(500, 900) / 10.0;

    if (client.connected()) {
      client.publish("sensor/temp", String(currentTemp, 1).c_str());
      client.publish("sensor/humidity", String(currentHumi, 1).c_str());
    }
  }
}