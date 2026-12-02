# Smart Conveyor Belt Monitor (NodeMCU ESP8266)

An IoT-based conveyor belt controller and monitor built on a **NodeMCU (ESP8266)**. It detects and counts objects, measures distance, monitors motor vibration, and automatically stops the belt when a fault is detected. Control and telemetry go through **MQTT**, and important events are logged to a server over **HTTP** (e.g. a Node-RED flow).

## Features

- **Object detection and counting** with an IR sensor
- **Distance measurement** with an HC-SR04 ultrasonic sensor
- **Vibration monitoring** with an MPU6050 accelerometer
- **Remote START / STOP** of the motor through MQTT
- **Automatic fault shutdown** on:
  - abnormal vibration
  - an object stuck in front of the sensor for too long
- **Live telemetry** published to MQTT every 2 seconds
- **Event logging** to an HTTP endpoint as JSON

## Hardware

| Component | Purpose |
|---|---|
| NodeMCU ESP8266 | Main controller with Wi-Fi |
| IR obstacle sensor | Object presence / counting |
| HC-SR04 ultrasonic sensor | Distance measurement |
| MPU6050 | Vibration sensing |
| Relay module | Switches the conveyor motor |
| Conveyor motor + separate power supply | Drives the belt |

### Wiring

| Device pin | NodeMCU pin |
|---|---|
| IR sensor OUT | D5 |
| HC-SR04 TRIG | D6 |
| HC-SR04 ECHO | D7 (**through a voltage divider**, see note) |
| Relay IN | D0 |
| MPU6050 SDA | D2 |
| MPU6050 SCL | D1 |
| MPU6050 VCC / GND | 3.3V / GND |

> **Notes**
> - The HC-SR04 ECHO pin outputs 5V, but the ESP8266 is only 3.3V tolerant. Use a resistor divider (e.g. 1kΩ + 2kΩ) on ECHO.
> - Power the motor from its own supply. Never power it from the NodeMCU. Add a flyback diode if the motor is DC.
> - The relay is configured as **active LOW**. If your module is active HIGH, swap `RELAY_ON` and `RELAY_OFF` in the code.
> - The IR sensor is assumed to output **LOW** when an object is detected (typical for most modules).

## Software Requirements

- Arduino IDE (with the ESP8266 board package installed)
- Libraries:
  - `PubSubClient`
  - `Adafruit MPU6050`
  - `Adafruit Unified Sensor`
  - `Adafruit BusIO`
  - `ESP8266WiFi` and `ESP8266HTTPClient` (included with the ESP8266 core)
- An MQTT broker (e.g. Mosquitto)
- An HTTP endpoint for events (e.g. a Node-RED `http in` node)

## Configuration

Edit these values at the top of the sketch:

```cpp
const char* ssid        = "YOUR_WIFI_NAME";
const char* password    = "YOUR_WIFI_PASSWORD";
const char* mqtt_server = "192.168.1.10";
const char* httpServer  = "http://192.168.1.10:1880/event";
```

Tunable thresholds:

| Constant | Default | Meaning |
|---|---|---|
| `vibrationLimit` | `15.0` | Vibration (m/s² deviation from 1 g) that triggers a fault |
| `stuckTime` | `10000` | Time in ms an object may stay at the same distance before the belt is stopped |

## Setup and Upload

1. Install the board package and libraries listed above.
2. Select **NodeMCU 1.0 (ESP-12E Module)** as the board.
3. Update the Wi-Fi and server settings.
4. Upload the sketch and open the Serial Monitor at **115200 baud**.
5. Wait for `Conveyor System Ready`.

The motor is **stopped on boot** and only starts when a `START` command is received.

## MQTT Topics

### Subscribed (commands)

| Topic | Payload | Action |
|---|---|---|
| `conveyor/control` | `START` | Starts the motor (ignored if a fault is active) |
| `conveyor/control` | `STOP` | Stops the motor |

Payloads are case-insensitive.

### Published (telemetry, every 2 s)

| Topic | Example payload |
|---|---|
| `conveyor/presence` | `OBJECT_DETECTED` / `NO_OBJECT` |
| `conveyor/distance` | `12.45` (cm, `-1.00` if no echo) |
| `conveyor/vibration` | `0.37` (m/s²) |
| `conveyor/status` | `RUNNING` / `STOPPED` |

Quick test with Mosquitto:

```bash
mosquitto_pub -h 192.168.1.10 -t conveyor/control -m START
mosquitto_sub -h 192.168.1.10 -t "conveyor/#" -v
```

## HTTP Events

Events are sent as `POST` requests with a JSON body:

```json
{"event": "Object detected"}
```

Events logged:

- `Object detected`
- `Manual START command`
- `Manual STOP command`
- `Abnormal vibration detected - Conveyor stopped`
- `Object stuck - Conveyor stopped`

## How It Works

1. **Startup:** the relay is switched off, the MPU6050 is initialised, and the board connects to Wi-Fi and the MQTT broker.
2. **Main loop (every ~100 ms):**
   - reads the IR, ultrasonic, and vibration sensors
   - counts a new object on each IR rising edge
   - stops the motor if vibration exceeds the limit while running
   - stops the motor if an object stays at an unchanged distance for longer than `stuckTime`
   - publishes telemetry every 2 seconds
3. **Fault handling:** on a fault, the motor stops, a flag is latched, and an event is logged. While the flag is set, `START` commands are ignored.

## Safety Notice

This project switches mains or high-power loads through a relay. Use proper insulation, fuses, and an emergency stop. Do not rely on this code alone for safety-critical applications.

## Project Structure

```
conveyor/
├── conveyor.ino   # Main sketch
└── README.md
```

## License

Released for educational use. Add your preferred license here.
