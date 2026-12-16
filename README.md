# ESP32-S3 Environment Monitoring and Control

Course project for **Internet of Things (IoT), Semester 261**. The project demonstrates temperature/humidity telemetry, local and cloud monitoring, device control, anomaly detection, OTA firmware updates, and a virtual assistant using YoloUNO/ESP32-S3, BLE, MQTT, Node-RED, and CoreIOT.

## Features and architecture

| Element | Implementation |
|---|---|
| T01 | Tasmota reads a DHT20 over I2C and publishes telemetry to CoreIOT. The Berry script/configuration steps are described in the report; the Berry script itself is not currently included in this repository. |
| T03 | YoloUNO BLE peripheral advertises DHT20 temperature/humidity characteristics. A Windows/Linux PC running Bleak reads notifications and publishes telemetry to CoreIOT. |
| T07 | ESP32-hosted web server provides a local sensor view and relay control over its own Wi-Fi AP. The current example firmware generates demonstration sensor values; connect a real sensor before treating these values as measurements. |
| T08 | Node-RED/Aedes receives local MQTT telemetry, forwards telemetry to CoreIOT, and routes CoreIOT RPC commands back to the local device. |
| T09 | A local Flask service loads the saved Isolation Forest model and classifies temperature/humidity observations. |
| T10 | Node-RED serves a local monitoring/control page with sensor values, anomaly status, and a relay control. |
| T11–T13 | CoreIOT dashboards, RPC controls, threshold rule chain, alarms, and notifications. These are configured on the CoreIOT instance; their setup and evidence are in the report. |
| T14 | CoreIOT OTA update for YoloUNO. Firmware title/version must match the CoreIOT firmware package. |
| N01 | The local page embeds the Tidio virtual-assistant widget. Configure its model/provider integration and project FAQ in Tidio; the FAQ source file is included. |

The BLE path and the local gateway path are separate demonstrations. The source and flow files include simulated/demo sensor input in some paths; confirm the input source before using displayed values as physical measurements.

## Repository layout

```text
.
├── T03_BLE_Node-20261215T145840Z-1-001/
│   ├── T03_central.py
│   └── T03_BLE_Node/
│       ├── platformio.ini
│       └── src/main.cpp
├── T07_T08_T09_T10_Gateway-20261215T145545Z-1-001/
│   ├── gateway_dashboard.json
│   └── T07_T08_T10_Gateway/
│       ├── T07_T08_esp32_webserver_mqtt.cpp
│       ├── T08_T10_nodered_gateway.json
│       ├── T10_ai_anomaly_server.py
│       ├── T10_tidio_chatbot_qa.csv
│       └── iso_forest.joblib
├── T14_ota_update/
│   ├── boards/yolo_uno.json
│   ├── platformio.ini
│   └── src/main.cpp
├── IoTReport_Completed.docx
└── Project_Annoucement_IoT.pdf
```

`.pio/` build outputs and IDE-generated files are ignored by Git. PlatformIO downloads the board platform and libraries on the first build.

## Requirements

- YoloUNO (ESP32-S3), DHT20 sensor, USB cable, and optionally a relay/actuator suitable for the board.
- A computer with Wi-Fi; Bluetooth is required to run the BLE central.
- PlatformIO Core/CLI (or VS Code with the PlatformIO extension).
- Python 3 and pip.
- Node.js LTS and Node-RED.
- A CoreIOT account and device access tokens for the devices used by the project.
- Tasmota firmware and access to its console for the T01 demonstration.

## Configuration and credentials

1. Connect the ESP32 and computer to the same 2.4 GHz Wi-Fi/hotspot for local MQTT. Configure the hotspot SSID/password and the computer's LAN IP in `T07_T08_esp32_webserver_mqtt.cpp`; its current broker IP is an example and must be replaced for your network.
2. Set the correct serial port in `T03_BLE_Node/platformio.ini` (the checked-in value is `COM24`) and in PlatformIO upload/monitor commands.
3. Configure the CoreIOT server and the access token for the relevant device in the BLE central and OTA firmware. Configure the CoreIOT MQTT broker credentials in Node-RED's broker configuration. Do not put real passwords or tokens in public source control.
4. Configure the external assistant/model integration and FAQ knowledge in the Tidio dashboard. The widget embed in the flow is not a substitute for configuring the assistant provider.
5. The local ESP32 AP for T07 is `ESP32_T07_AP`; the firmware source contains its demonstration password. Change it before deployment and do not expose this development AP on an untrusted network.

The repository uses plain MQTT on port 1883 in its examples. This is suitable only for a controlled lab network; do not send production credentials or sensitive telemetry over an untrusted network without adding transport security.

## Python environment

From the repository root, in PowerShell:

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
python -m pip install bleak paho-mqtt flask numpy scikit-learn joblib
```

The BLE central uses `bleak` and `paho-mqtt`. The anomaly service uses Flask, NumPy, scikit-learn, and joblib. The serialized model must remain compatible with the installed scikit-learn version.

## Build and run

### T03: BLE sensor and PC central

Edit the port in `T03_BLE_Node/platformio.ini`, configure the CoreIOT device token in `T03_central.py`, and connect the board over USB:

```powershell
pio run -d .\T03_BLE_Node-20261215T145840Z-1-001\T03_BLE_Node
pio run -d .\T03_BLE_Node-20261215T145840Z-1-001\T03_BLE_Node -t upload
pio device monitor -p COM24 -b 115200
```

In another terminal, with the BLE central's broker/token settings configured:

```powershell
python .\T03_BLE_Node-20261215T145840Z-1-001\T03_central.py
```

The central scans for `BTL_DHT20`, connects to its Environmental Sensing service, subscribes to temperature and humidity notifications, and publishes the decoded values to CoreIOT. Confirm the board is advertising and the CoreIOT device token is for the intended BLE device.

### T07: ESP32 on-device web server

`T07_T08_esp32_webserver_mqtt.cpp` is a standalone Arduino-style source file, not a PlatformIO project. Open it in an ESP32 Arduino project (or create a PlatformIO project and place it at `src/main.cpp`), install the ESP32 board support and PubSubClient library, configure Wi-Fi/MQTT values, then compile and flash over USB. The firmware runs the page at the AP address printed to Serial (normally `http://192.168.4.1/`); `/api/sensors` returns JSON and `/api/relay` toggles the output.

The current example assigns generated values rather than reading a DHT20. Verify the relay pin and electrical interface for the actual board before connecting an actuator.

### T08–T10: Node-RED gateway and anomaly service

Install Node-RED and the required palette nodes:

- `node-red-contrib-aedes`
- `node-red-dashboard` for the legacy `gateway_dashboard.json` flow

Start the anomaly service from the directory containing both the Python file and model. The relative model path in the service expects this working directory:

```powershell
cd .\T07_T08_T09_T10_Gateway-20261215T145545Z-1-001\T07_T08_T10_Gateway
python .\T10_ai_anomaly_server.py
```

In a second terminal, start Node-RED and import one of the flow exports:

```powershell
node-red
```

- `T07_T08_T09_T10_Gateway-20261215T145545Z-1-001\T07_T08_T10_Gateway\T08_T10_nodered_gateway.json` is the current combined gateway flow. It receives local sensor topics, calls `http://127.0.0.1:5000/predict`, forwards telemetry to CoreIOT, handles CoreIOT RPC, and serves the local page at `http://localhost:1880/gateway`.
- `T07_T08_T09_T10_Gateway-20261215T145545Z-1-001\gateway_dashboard.json` is a separate dashboard-oriented flow. Its page is served by the Node-RED Dashboard at `http://localhost:1880/ui`.

Configure the local broker and CoreIOT broker credentials in Node-RED, then Deploy. The combined flow includes an inject-based simulated sensor source for testing; disable that inject when using real device telemetry. For hardware use, ensure the ESP32 and Node-RED host both point to the same reachable local MQTT broker.

### T14: OTA update

Build and flash the initial firmware over USB:

```powershell
pio run -d .\T14_ota_update
pio run -d .\T14_ota_update -t upload
```

The OTA binary is generated at `T14_ota_update\.pio\build\yolo_uno\firmware.bin`. To reproduce the visual version change, build the baseline with firmware title `YOLO_UNO_FW`, version `1.0`, and a 1000 ms blink interval. Then build version `1.1` with the same title and a 150 ms interval, but do not flash that second binary over USB. Upload its `firmware.bin` to the matching CoreIOT OTA package and assign the package/version to the `YOLO_UNO_01` device. Keep the device online and authenticated over Wi-Fi while it downloads and reboots.

Before creating either image, make the version string and blink timing consistent in the source. The current source has both a FreeRTOS blink task and a loop-based GPIO48 toggle; use only one GPIO48 blink implementation during the demonstration so they do not compete. Confirm the active version in Serial/CoreIOT and the LED behavior after reboot.

## Test evidence and known limitations

- The report records I2C/Tasmota and BLE readings, CoreIOT dashboard/RPC, threshold rule, and alarm notification observations.
- Chapter 4 marks measurements without supporting logs as unmeasured and describes how to collect them. Do not interpret source code or simulated data as a measured hardware result.
- T01 Berry code and CoreIOT dashboard/rule-chain exports are not included as standalone source files; follow the report and configure these components in Tasmota/CoreIOT.
- The OTA flow requires a matching firmware title, version, device assignment, reachable Wi-Fi, and a valid device token.
- The BLE firmware may require reset after a central disconnect before it advertises again, as noted in the report.
- `IoTReport_Completed.docx` contains additional implementation details, figures, test scenarios, and references. `Project_Annoucement_IoT.pdf` is the course specification.
