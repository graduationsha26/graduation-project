# Research: MQTT Client & CMG Stabilization

**Feature**: 005-mqtt-cmg-stabilization
**Date**: 2026-02-05

## 1. PubSubClient MQTT Library Best Practices

### Decision
Use PubSubClient library (already in platformio.ini) with QoS 1 for sensor data publishing.

### Rationale
- PubSubClient is mature, lightweight, and well-documented for ESP32
- Already included in project dependencies (v2.8)
- Supports QoS 0 and 1 (not QoS 2, but QoS 1 sufficient for at-least-once delivery)
- Keep-alive configurable via `setKeepAlive()` method

### Key Implementation Details
- Maximum message size: 256 bytes default, configurable via `MQTT_MAX_PACKET_SIZE`
- Non-blocking: `loop()` must be called regularly (recommend every 10ms)
- Connection callback for handling reconnection
- Buffer size must accommodate full sensor payload (~200 bytes)

### Alternatives Considered
- **AsyncMqttClient**: Better for async operation but adds complexity; not needed for 100Hz polling
- **ESP-MQTT (ESP-IDF)**: Lower level, would require abandoning Arduino framework

---

## 2. JSON Message Formatting Strategy

### Decision
Use ArduinoJson (already in platformio.ini v7.0.0) with compact serialization.

### Rationale
- ArduinoJson v7 has improved memory efficiency
- StaticJsonDocument avoids heap fragmentation on ESP32
- Compact JSON minimizes bandwidth for 100Hz transmission

### Message Format
```json
{
  "ts": 1707134400000,
  "id": "GLOVE-001",
  "a": [0.01, 0.02, 9.81],
  "g": [0.1, -0.2, 0.0],
  "m": [25.0, -12.5, 45.0],
  "f": [45, 60, 55, 70, 30],
  "o": [0.1, -2.5, 180.0]
}
```

Key abbreviations to reduce payload:
- `ts`: timestamp (ms)
- `id`: device_id
- `a`: accelerometer [x,y,z] in g
- `g`: gyroscope [x,y,z] in deg/s
- `m`: magnetometer [x,y,z] in µT
- `f`: flex sensors [thumb,index,middle,ring,pinky] in %
- `o`: orientation [roll,pitch,yaw] in degrees

Estimated size: ~150 bytes per message

### Alternatives Considered
- **MessagePack**: More compact but harder to debug; JSON readable in broker logs
- **Raw binary**: Most compact but loses interoperability and debugging ease

---

## 3. Circular Buffer Design for Network Outages

### Decision
Implement fixed-size circular buffer in RAM (500 samples, ~75KB).

### Rationale
- 500 samples at 100Hz = 5 seconds of data retention
- RAM-based for speed (no flash wear)
- Circular buffer pattern: O(1) insert, O(1) read, no memory fragmentation

### Implementation Approach
```cpp
struct BufferedMessage {
    uint64_t timestamp;
    float accel[3];
    float gyro[3];
    float mag[3];
    uint8_t flex[5];
    float orientation[3];
};  // ~60 bytes

#define BUFFER_CAPACITY 500
BufferedMessage buffer[BUFFER_CAPACITY];  // ~30KB
uint16_t head = 0;
uint16_t tail = 0;
uint16_t count = 0;
```

### Buffer Operations
- **Add**: `buffer[head] = data; head = (head + 1) % BUFFER_CAPACITY; if (count < BUFFER_CAPACITY) count++;`
- **Remove**: `if (count > 0) { data = buffer[tail]; tail = (tail + 1) % BUFFER_CAPACITY; count--; }`
- **Batch drain**: On reconnection, drain all buffered messages before resuming real-time

### Alternatives Considered
- **SPIFFS storage**: Slower, adds flash wear; not suitable for 100Hz
- **PSRAM**: ESP32 has PSRAM but not all boards; stick with internal RAM

---

## 4. ESC PWM Control for Brushless Motor

### Decision
Use ESP32 LEDC (LED Control) peripheral for 50Hz PWM generation.

### Rationale
- LEDC provides 16 independent PWM channels
- Precise timing for ESC protocol (1000-2000µs pulse at 50Hz)
- No external library needed; Arduino framework provides `ledcSetup()` and `ledcWrite()`

### Implementation Details
- **Frequency**: 50Hz (20ms period)
- **Resolution**: 16-bit (65536 levels) for precise pulse width
- **Pulse calculation**: `duty = (pulse_us * 65536) / 20000`
  - 1000µs (motor off) = 3277 duty
  - 1500µs (mid throttle) = 4915 duty
  - 2000µs (full throttle) = 6554 duty

### Soft Start/Stop
- Linear ramp over 3 seconds: increment duty every 30ms
- Step size: `(target_duty - current_duty) / 100` per step (100 steps over 3s)

### Alternatives Considered
- **ESP32Servo library**: Abstracts PWM but less control over timing
- **Hardware timer**: More complex, LEDC sufficient for 50Hz

---

## 5. Servo Control for Gimbal

### Decision
Use ESP32Servo library for gimbal servo control (2 channels).

### Rationale
- Standard hobby servo protocol (same as ESC: 50Hz, 1000-2000µs)
- ESP32Servo library provides clean API with angle-based control
- Handles LEDC channel allocation automatically

### Implementation Details
- **Servo 1**: Pitch axis (channel 0)
- **Servo 2**: Yaw/Roll axis (channel 1)
- **Range**: Configurable min/max angles with software limits
- **Speed limiting**: Move in increments to prevent jerky motion

### Software Limits
- Store mechanical limits in config.h
- Clamp commanded angles before sending to servo
- Example: `angle = constrain(angle, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);`

### Alternatives Considered
- **Direct LEDC**: More manual but less abstraction; ESP32Servo cleaner for servo-specific use

---

## 6. MQTT Topic Structure

### Decision
Use hierarchical topic structure under `tremo/` namespace.

### Topics
| Topic | Direction | Purpose |
|-------|-----------|---------|
| `tremo/sensors` | Device → Broker | Sensor data at 100Hz |
| `tremo/commands` | Broker → Device | Remote commands (OTA, calibrate, mode) |
| `tremo/status` | Bidirectional | Heartbeat and acknowledgments |
| `tremo/status/{device_id}` | Device → Broker | Device-specific status |

### Command Message Format
```json
{
  "cmd": "calibrate",
  "params": {}
}
```

Supported commands:
- `"ota"`: Trigger OTA update (params: `{"url": "..."}`)
- `"calibrate"`: Enter calibration mode (params: `{"type": "gyro"|"mag"|"flex"}`)
- `"mode"`: Change operating mode (params: `{"mode": "normal"|"standby"|"diagnostic"}`)

### Rationale
- Hierarchical topics enable wildcard subscriptions for backend
- Separate topics for different message types improves broker routing
- Device-specific status topic allows targeted monitoring

---

## 7. Reconnection Strategy

### Decision
Implement exponential backoff with jitter for reconnection attempts.

### Implementation
```cpp
uint32_t backoff_ms = 1000;  // Start at 1 second
const uint32_t max_backoff = 30000;  // Max 30 seconds

void reconnect() {
    while (!client.connected()) {
        if (client.connect(device_id, mqtt_user, mqtt_pass)) {
            backoff_ms = 1000;  // Reset on success
            // Drain buffer
            drain_buffer();
        } else {
            delay(backoff_ms + random(0, 500));  // Add jitter
            backoff_ms = min(backoff_ms * 2, max_backoff);
        }
    }
}
```

### Rationale
- Exponential backoff prevents thundering herd on broker
- Jitter prevents synchronized reconnection attempts from multiple devices
- Max backoff ensures recovery within reasonable time

---

## 8. CMG Pin Allocation

### Decision
Add CMG pins to config.example.h using available GPIO pins.

### Pin Assignments
| Function | GPIO | Notes |
|----------|------|-------|
| ESC Signal | 13 | LEDC channel 2 |
| Servo 1 (Pitch) | 14 | LEDC channel 3 |
| Servo 2 (Yaw) | 15 | LEDC channel 4 |

### Rationale
- GPIO 13, 14, 15 are general-purpose and not used by existing modules
- Avoid GPIO 0, 2 (boot strapping), 6-11 (flash), 34-39 (input only)
- Keep I2C (21, 22) and ADC1 (32-36, 39) for sensors

---

## Summary of Dependencies

| Dependency | Version | Status |
|------------|---------|--------|
| PubSubClient | 2.8 | Already in platformio.ini |
| ArduinoJson | 7.0.0 | Already in platformio.ini |
| WiFiManager | 2.0.16 | Already in platformio.ini |
| ESP32Servo | 0.13.0 | **ADD to platformio.ini** |

## Open Items

None. All technical decisions resolved.
