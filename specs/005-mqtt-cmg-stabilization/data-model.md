# Data Model: MQTT Client & CMG Stabilization

**Feature**: 005-mqtt-cmg-stabilization
**Date**: 2026-02-05

## Entities

### 1. SensorMessage

Data packet transmitted to MQTT broker at 100Hz.

| Field | Type | Description | Source |
|-------|------|-------------|--------|
| timestamp | uint64 | Milliseconds since boot | `millis()` |
| device_id | string(32) | Unique device identifier | config.h `DEVICE_ID` |
| accel | float[3] | Accelerometer X,Y,Z in g | CalibratedIMU.accel |
| gyro | float[3] | Gyroscope X,Y,Z in deg/s | CalibratedIMU.gyro |
| mag | float[3] | Magnetometer X,Y,Z in µT | CalibratedIMU.mag |
| flex | uint8[5] | Flex sensor % (0-100) | FlexReading.percent |
| orientation | float[3] | Roll, pitch, yaw in degrees | Orientation |

**Relationships**: Composed from existing `FullSensorData` structure.

**Validation Rules**:
- timestamp must be > last transmitted timestamp
- device_id must match configured DEVICE_ID
- accel values typically in range [-16, 16] g
- gyro values typically in range [-2000, 2000] deg/s
- flex values clamped to [0, 100]

---

### 2. CommandMessage

Directive received from broker to control device behavior.

| Field | Type | Description | Valid Values |
|-------|------|-------------|--------------|
| cmd | string | Command type | "ota", "calibrate", "mode" |
| params | object | Command-specific parameters | See below |

**Command Parameters**:

| Command | Param | Type | Description |
|---------|-------|------|-------------|
| ota | url | string | Firmware binary URL |
| calibrate | type | string | "gyro", "mag", "flex" |
| mode | mode | string | "normal", "standby", "diagnostic" |

**State Transitions**:
- `mode: "standby"` → Stops sensor publishing, motor off
- `mode: "normal"` → Resumes sensor publishing
- `mode: "diagnostic"` → Publishes extended debug info

---

### 3. BufferedMessage

Compact sensor data stored in circular buffer during network outage.

| Field | Type | Size | Description |
|-------|------|------|-------------|
| timestamp | uint64 | 8 bytes | Capture time |
| accel | float[3] | 12 bytes | Accelerometer |
| gyro | float[3] | 12 bytes | Gyroscope |
| mag | float[3] | 12 bytes | Magnetometer |
| flex | uint8[5] | 5 bytes | Flex percentages |
| orientation | float[3] | 12 bytes | Euler angles |
| **Total** | | **61 bytes** | Per sample |

**Storage**: 500 samples × 61 bytes = 30,500 bytes (~30KB)

---

### 4. MQTTClientState

Runtime state tracking for MQTT connection management.

| Field | Type | Description |
|-------|------|-------------|
| connected | bool | Current connection status |
| last_publish | uint64 | Timestamp of last successful publish |
| reconnect_count | uint32 | Number of reconnection attempts |
| backoff_ms | uint32 | Current backoff delay |
| buffer_count | uint16 | Messages in offline buffer |

**State Machine**:
```
DISCONNECTED → CONNECTING → CONNECTED → PUBLISHING
      ↑                          |
      └──────────────────────────┘ (on error)
```

---

### 5. CMGMotorState

Brushless motor control state.

| Field | Type | Description |
|-------|------|-------------|
| enabled | bool | Motor enable flag |
| target_speed | uint16 | Target pulse width (1000-2000µs) |
| current_speed | uint16 | Current pulse width |
| ramping | bool | Soft start/stop in progress |
| ramp_step | uint16 | Duty increment per step |

**States**:
- `STOPPED`: Motor off, pulse = 1000µs
- `RAMPING_UP`: Soft start in progress
- `RUNNING`: At target speed
- `RAMPING_DOWN`: Soft stop in progress

---

### 6. GimbalServoState

Gimbal servo position tracking.

| Field | Type | Description |
|-------|------|-------------|
| current_angle | float[2] | Current servo angles [pitch, yaw] |
| target_angle | float[2] | Target servo angles |
| min_angle | float[2] | Minimum allowed angles |
| max_angle | float[2] | Maximum allowed angles |

**Constraints**:
- Angles clamped to [min_angle, max_angle] before command
- Movement rate limited to prevent servo damage

---

## Configuration Extensions

### config.example.h Additions

```cpp
// ============================================================================
// MQTT Configuration (existing section - add keep-alive)
// ============================================================================
#define MQTT_KEEP_ALIVE_SEC 15       // Keep-alive interval in seconds
#define MQTT_BUFFER_SIZE 256         // Max message size

// ============================================================================
// Message Buffer Configuration
// ============================================================================
#define OFFLINE_BUFFER_CAPACITY 500  // Number of samples to buffer
#define MQTT_PUBLISH_RATE_HZ 100     // Publishing rate

// ============================================================================
// CMG Motor Configuration
// ============================================================================
#define ESC_PIN 13                   // ESC signal output
#define ESC_FREQ_HZ 50               // ESC PWM frequency
#define ESC_MIN_US 1000              // Minimum pulse width (motor off)
#define ESC_MAX_US 2000              // Maximum pulse width (full speed)
#define ESC_RAMP_TIME_MS 3000        // Soft start/stop duration

// ============================================================================
// Gimbal Servo Configuration
// ============================================================================
#define SERVO_PITCH_PIN 14           // Pitch servo signal
#define SERVO_YAW_PIN 15             // Yaw servo signal
#define SERVO_MIN_ANGLE -45          // Minimum gimbal angle (degrees)
#define SERVO_MAX_ANGLE 45           // Maximum gimbal angle (degrees)
#define SERVO_UPDATE_RATE_MS 20      // Servo update interval
```

---

## Memory Budget

| Component | RAM Usage | Notes |
|-----------|-----------|-------|
| Offline Buffer | ~30 KB | 500 × 61 bytes |
| MQTT RX Buffer | 256 bytes | PubSubClient internal |
| JSON Document | 512 bytes | StaticJsonDocument |
| CMG State | ~50 bytes | Motor + servo state |
| **Total New** | **~31 KB** | Within ESP32 capacity |

ESP32 has ~320KB SRAM; existing firmware uses ~50KB; total ~81KB (25% utilization).
