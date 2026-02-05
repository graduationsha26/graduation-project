# ESP32 Smart Glove Firmware

Firmware for the ESP32-based smart glove tremor monitoring device.

## Features

- WiFi configuration via captive portal
- 9-axis IMU (MPU9250) data collection at 100Hz
- 5-channel flex sensor support
- Mahony sensor fusion for orientation
- Real-time MQTT data transmission at 100Hz
- Offline data buffering (500 samples)
- Automatic connection recovery with exponential backoff
- Over-the-air (OTA) firmware updates
- Visual status indication via RGB LED
- CMG motor control with soft start/stop
- 2-axis gimbal servo control with rate limiting
- Remote command reception via MQTT

## Hardware Requirements

- ESP32 development board (ESP32-WROOM-32 or equivalent)
- MPU9250 9-axis IMU sensor
- 5x Flex sensors (resistive bend sensors)
- RGB LED (or 3 separate LEDs)
- I2C connections (SDA, SCL)
- USB cable for programming

### Optional CMG Hardware
- Brushless motor with ESC (Electronic Speed Controller)
- 2x Hobby servos for gimbal
- Appropriate power supply for motors

## Software Requirements

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- Git
- Serial terminal (PlatformIO monitor, PuTTY, or screen)

## Setup

### 1. Clone Repository

```bash
git clone <repository-url>
cd Web/firmware
```

### 2. Configure Credentials

Copy the configuration template and edit it:

```bash
cp include/config.example.h include/config.h
```

Edit `include/config.h` with your:
- Device ID
- MQTT broker IP/hostname
- Hardware pin assignments

**Important**: `config.h` is gitignored and should never be committed.

### 3. Install Dependencies

PlatformIO will automatically install dependencies listed in `platformio.ini`:
- WiFiManager (v2.0.16+)
- PubSubClient (v2.8+)
- ArduinoJson (v7.0.0+)
- ESP32Servo (v0.13.0+)

### 4. Build and Upload

Using PlatformIO CLI:

```bash
pio run                # Build
pio run -t upload      # Upload to device
pio device monitor     # Open serial monitor
```

Or using VS Code:
- Click ✓ (checkmark) to build
- Click → (right arrow) to upload
- Click 🔌 (plug) to open serial monitor

## First-Time Setup

1. Power on the device
2. Device will create WiFi network: `SmartGlove-Setup`
3. Connect to this network from your phone/computer
4. Captive portal opens automatically (or navigate to `http://192.168.4.1`)
5. Select your WiFi network and enter password
6. Device will connect and save credentials

## LED Status Indicators

| LED State | Meaning |
|-----------|---------|
| Blue solid | Setup mode (captive portal active) |
| Yellow slow blink | Connecting to WiFi |
| Yellow fast blink | WiFi connected, MQTT connecting |
| Green solid | Online (WiFi + MQTT connected) |
| Red solid | Error (sensor failure, etc.) |
| Red double blink | Low battery warning |

## MQTT Topics

**Published by device:**
- `tremo/sensors` - Real-time sensor data at 100Hz (QoS 1)
- `tremo/status/{device_id}` - Device status every 10 seconds

**Subscribed by device:**
- `tremo/commands` - Remote commands (OTA, calibration, mode changes, motor/gimbal control)
- `tremo/status` - Heartbeat acknowledgments

### Sensor Data Format (tremo/sensors)

```json
{
  "ts": 12345,
  "id": "GLOVE-001",
  "a": [0.01, 0.02, 9.81],
  "g": [0.1, -0.2, 0.0],
  "m": [25.0, -12.5, 45.0],
  "f": [45, 60, 55, 70, 30],
  "o": [0.1, -2.5, 180.0]
}
```

Fields: `ts` (timestamp), `id` (device), `a` (accelerometer), `g` (gyroscope), `m` (magnetometer), `f` (flex%), `o` (orientation)

### Remote Commands

| Command | Parameters | Description |
|---------|------------|-------------|
| `mode` | `{"mode": "normal\|standby\|diagnostic"}` | Change operating mode |
| `calibrate` | `{"type": "gyro\|mag\|flex"}` | Trigger calibration |
| `ota` | `{"url": "..."}` | Trigger OTA update |
| `motor_start` | - | Start CMG motor |
| `motor_stop` | - | Stop CMG motor |
| `motor_speed` | `{"speed": 0-100}` | Set motor speed % |
| `gimbal_pitch` | `{"angle": -45..45}` | Set pitch angle |
| `gimbal_yaw` | `{"angle": -45..45}` | Set yaw angle |
| `gimbal_center` | - | Center gimbal |

## Troubleshooting

### Device won't connect to WiFi

1. Verify credentials are correct
2. Ensure 2.4 GHz network (ESP32 doesn't support 5 GHz)
3. Check LED: yellow blinking = attempting connection
4. Factory reset: hold BOOT button for 10 seconds

### No sensor data

1. Check I2C wiring (SDA to GPIO 21, SCL to GPIO 22)
2. Verify MPU9250 address (0x68 or 0x69)
3. Look for `[ERROR] IMU initialization failed` in serial output
4. Check sensor power supply (3.3V, NOT 5V)

### MQTT not connecting

1. Verify broker is running: `mosquitto -v`
2. Check firewall allows port 1883
3. Verify MQTT_BROKER IP in config.h
4. Check serial output for connection errors

## Development

### Running Tests

```bash
pio test               # Run all tests
pio test -e native     # Run on native platform
```

### Debugging

Enable verbose logging in `platformio.ini`:

```ini
build_flags =
    -DCORE_DEBUG_LEVEL=5
```

### OTA Updates

Once device is online, upload wirelessly:

```bash
pio run -t upload --upload-port <device-ip>
```

## Project Structure

```
firmware/
├── platformio.ini          # PlatformIO configuration
├── include/                # Header files
│   ├── config.h            # User credentials (gitignored)
│   ├── config.example.h    # Template
│   ├── types.h             # Core data structures
│   ├── imu_types.h         # IMU and sensor types
│   ├── imu.h               # IMU driver
│   ├── fusion.h            # Mahony sensor fusion
│   ├── flex.h              # Flex sensor driver
│   ├── calibration.h       # Calibration routines
│   ├── mqtt_client.h       # MQTT communication
│   ├── message_buffer.h    # Offline data buffering
│   ├── cmg_motor.h         # CMG brushless motor control
│   ├── cmg_gimbal.h        # CMG gimbal servo control
│   ├── led_status.h        # LED status indication
│   └── debug.h             # Debug macros
├── src/                    # Implementation files
│   ├── main.cpp            # Main entry point
│   ├── imu.cpp
│   ├── fusion.cpp
│   ├── flex.cpp
│   ├── calibration.cpp
│   ├── mqtt_client.cpp
│   ├── message_buffer.cpp
│   ├── cmg_motor.cpp
│   ├── cmg_gimbal.cpp
│   └── led_status.cpp
└── test/                   # Unit tests
```

## License

See repository root for license information.
