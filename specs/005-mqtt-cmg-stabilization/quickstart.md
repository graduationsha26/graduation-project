# Quickstart: MQTT Client & CMG Stabilization

**Feature**: 005-mqtt-cmg-stabilization
**Date**: 2026-02-05

## Prerequisites

- ESP32 development board with firmware from features 001-002 flashed
- MQTT broker running (e.g., Mosquitto on backend server)
- ESC connected to brushless motor (for CMG testing)
- 2x hobby servos for gimbal (optional, for CMG testing)

## Configuration

### 1. Update config.h

Copy new settings from `config.example.h`:

```cpp
// MQTT Configuration
#define MQTT_BROKER "192.168.1.100"   // Your broker IP
#define MQTT_PORT 1883
#define MQTT_USER ""                   // Leave empty if no auth
#define MQTT_PASS ""
#define MQTT_KEEP_ALIVE_SEC 15

// CMG Pins (connect hardware)
#define ESC_PIN 13
#define SERVO_PITCH_PIN 14
#define SERVO_YAW_PIN 15
```

### 2. Update platformio.ini

Add ESP32Servo library if not present:

```ini
lib_deps =
    tzapu/WiFiManager@^2.0.16
    knolleary/PubSubClient@^2.8
    bblanchon/ArduinoJson@^7.0.0
    madhephaestus/ESP32Servo@^0.13.0  ; ADD THIS
```

### 3. Wire Hardware

| Component | ESP32 Pin | Notes |
|-----------|-----------|-------|
| ESC Signal | GPIO 13 | Yellow/white wire to ESC |
| Servo 1 | GPIO 14 | Pitch axis |
| Servo 2 | GPIO 15 | Yaw axis |
| ESC/Servo Ground | GND | Common ground required |

## Build & Flash

```bash
cd firmware
pio run -t upload
pio device monitor
```

## Verify Operation

### 1. Check MQTT Connection

In serial monitor, look for:
```
[INFO] MQTT connected to 192.168.1.100:1883
[INFO] Subscribed to tremo/commands
[INFO] Subscribed to tremo/status
```

### 2. Monitor Sensor Data

Using mosquitto_sub on backend:
```bash
mosquitto_sub -h localhost -t "tremo/sensors" -v
```

Expected output (100 messages/second):
```json
tremo/sensors {"ts":12345,"id":"GLOVE-001","a":[0.01,-0.02,9.81],"g":[0.1,-0.2,0.0],"m":[25.0,-12.5,45.0],"f":[45,60,55,70,30],"o":[0.1,-2.5,180.0]}
```

### 3. Send Commands

Test calibration command:
```bash
mosquitto_pub -h localhost -t "tremo/commands" -m '{"cmd":"calibrate","params":{"type":"gyro"}}'
```

Test mode change:
```bash
mosquitto_pub -h localhost -t "tremo/commands" -m '{"cmd":"mode","params":{"mode":"diagnostic"}}'
```

### 4. Check Device Status

```bash
mosquitto_sub -h localhost -t "tremo/status/+" -v
```

Expected output (every 10 seconds):
```json
tremo/status/GLOVE-001 {"id":"GLOVE-001","fw":"1.0.0","up":3600,"buf":0,"rssi":-45,"mode":"normal","motor":{"on":false,"spd":1000},"gimbal":{"p":0.0,"y":0.0}}
```

## Test Network Resilience

1. Disconnect WiFi router
2. Observe serial monitor: `[WARN] MQTT disconnected, buffering...`
3. After 5+ seconds, reconnect router
4. Observe: `[INFO] MQTT reconnected, draining buffer (N samples)...`
5. Verify all buffered data arrives at broker

## Test CMG Motor (Careful!)

**WARNING**: Ensure motor is secured. Brushless motors are powerful.

1. Send motor enable via MQTT or serial command
2. Observe soft start (3 second ramp)
3. Send motor disable
4. Observe soft stop (3 second ramp)

## Troubleshooting

| Issue | Check |
|-------|-------|
| No MQTT connection | Verify broker IP, port, credentials in config.h |
| Messages not arriving | Check WiFi connection, broker firewall |
| Buffer not draining | Ensure QoS 1; check broker ACL permissions |
| Motor not starting | Verify ESC calibration; check power supply |
| Servo jitter | Check power supply; verify common ground |

## API Reference

See [contracts/mqtt-messages.json](contracts/mqtt-messages.json) for full message schemas.
