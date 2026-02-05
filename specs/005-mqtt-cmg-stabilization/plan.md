# Implementation Plan: MQTT Client & CMG Stabilization

**Branch**: `005-mqtt-cmg-stabilization` | **Date**: 2026-02-05 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/005-mqtt-cmg-stabilization/spec.md`

## Summary

Implement MQTT client for real-time sensor data transmission (100Hz) with local buffering for network resilience, and Control Moment Gyroscope (CMG) stabilization control including brushless motor ESC control and gimbal servo positioning. Integrates with existing IMU and flex sensor modules from feature 002.

## Technical Context

**Language/Version**: C++ (Arduino framework for ESP32)
**Primary Dependencies**: PubSubClient (MQTT), ArduinoJson (JSON serialization), ESP32Servo (PWM control)
**Storage**: ESP32 NVS for configuration, RAM circular buffer for sensor data (500 samples)
**Testing**: PlatformIO test framework, Serial monitor validation
**Target Platform**: ESP32 (Espressif32 platform)
**Project Type**: Firmware (embedded)
**Performance Goals**: 100Hz publish rate (10ms interval), <5 second reconnection recovery
**Constraints**: ~50KB RAM for buffer, QoS 1 latency overhead, WiFi bandwidth limits
**Scale/Scope**: Single device, ~15 data fields per message, 100 messages/second

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Status | Evidence |
|-----------|--------|----------|
| I. Real-Time Data Integrity | PASS | 100Hz transmission maintains real-time flow; local buffer preserves data during outages; timestamps synchronized |
| II. Documentation First | PASS | All modules will have Doxygen headers; contracts defined in this plan |
| III. Code Review Required | PASS | Feature branch workflow enforces PR review before merge |
| IV. Separation of Concerns | PASS | Firmware handles data collection/transmission only; no business logic; communicates via MQTT interface |
| V. Security by Default | PASS | MQTT credentials from config.h (gitignored); no hardcoded secrets |

**Technology Constraints Compliance**:
- Firmware: C++ for ESP32, Arduino framework - COMPLIANT
- Communication: MQTT for firmware-to-backend - COMPLIANT
- Credentials: Stored in config.h (gitignored) - COMPLIANT

## Project Structure

### Documentation (this feature)

```text
specs/005-mqtt-cmg-stabilization/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/           # Phase 1 output (MQTT message schemas)
└── tasks.md             # Phase 2 output (/speckit.tasks command)
```

### Source Code (repository root)

```text
firmware/
├── platformio.ini           # Build configuration (add ESP32Servo dependency)
├── include/
│   ├── config.example.h     # Template with CMG pin config (update)
│   ├── types.h              # Core types (existing)
│   ├── imu_types.h          # Sensor types (existing)
│   ├── mqtt_client.h        # NEW: MQTT client API
│   ├── message_buffer.h     # NEW: Circular buffer for offline storage
│   ├── cmg_motor.h          # NEW: Brushless motor ESC control
│   └── cmg_gimbal.h         # NEW: Gimbal servo control
└── src/
    ├── main.cpp             # Main loop (integrate MQTT + CMG)
    ├── mqtt_client.cpp      # NEW: MQTT implementation
    ├── message_buffer.cpp   # NEW: Buffer implementation
    ├── cmg_motor.cpp        # NEW: Motor control implementation
    └── cmg_gimbal.cpp       # NEW: Gimbal control implementation
```

**Structure Decision**: Follows existing firmware module pattern with header/source separation. New modules (mqtt_client, message_buffer, cmg_motor, cmg_gimbal) mirror existing imu, flex, calibration pattern.

## Complexity Tracking

No complexity violations. All additions follow established patterns.

## Post-Design Constitution Re-Check

| Principle | Status | Post-Design Evidence |
|-----------|--------|---------------------|
| I. Real-Time Data Integrity | PASS | JSON schema validates message format; buffer design ensures no data loss |
| II. Documentation First | PASS | Contracts defined in JSON schema; quickstart guide created |
| III. Code Review Required | PASS | Feature branch ready for PR workflow |
| IV. Separation of Concerns | PASS | MQTT topics define clear interface boundary with backend |
| V. Security by Default | PASS | No secrets in contracts; config.h pattern maintained |

## Generated Artifacts

| Artifact | Path | Description |
|----------|------|-------------|
| Research | [research.md](research.md) | Technology decisions and rationale |
| Data Model | [data-model.md](data-model.md) | Entity definitions and memory budget |
| Contracts | [contracts/mqtt-messages.json](contracts/mqtt-messages.json) | MQTT message JSON schemas |
| Quickstart | [quickstart.md](quickstart.md) | Developer setup guide |

## Next Steps

Run `/speckit.tasks` to generate implementation task breakdown.
