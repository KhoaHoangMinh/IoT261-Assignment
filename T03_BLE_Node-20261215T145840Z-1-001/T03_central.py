import asyncio
import json
import struct
from bleak import BleakClient, BleakScanner
import paho.mqtt.client as mqtt

NAME = "BTL_DHT20"
TEMP = "00002a6e-0000-1000-8000-00805f9b34fb"
HUM = "00002a6f-0000-1000-8000-00805f9b34fb"
BROKER = "app.coreiot.io"
PORT = 1883
ACCESS_TOKEN = "txLEKPOoZrQTAS0vgqVf"   # device BTL_BLE_T03 -> Copy access token (tu dan vao day)
data = {}

client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="BTL_T03_CENTRAL")


def on_temp(_, d):
    data["temperature"] = struct.unpack("<h", d)[0] / 100


def on_hum(_, d):
    data["humidity"] = struct.unpack("<H", d)[0] / 100
    print(data)
    client.publish("v1/devices/me/telemetry", json.dumps(data))


async def main():
    if not ACCESS_TOKEN:
        print("Chua dan ACCESS_TOKEN")
        return
    client.username_pw_set(ACCESS_TOKEN)
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()
    dev = await BleakScanner.find_device_by_name(NAME, timeout=10)
    if dev is None:
        print("Khong thay", NAME)
        return
    async with BleakClient(dev) as c:
        print("Connected:", dev.address)
        await c.start_notify(TEMP, on_temp)
        await c.start_notify(HUM, on_hum)
        while c.is_connected:
            await asyncio.sleep(1)


asyncio.run(main())
