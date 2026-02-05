# Tasks: MQTT Client & CMG Stabilization

**Input**: Design documents from `/specs/005-mqtt-cmg-stabilization/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/

**Organization**: Tasks are grouped by user story to enable independent implementation and testing of each story.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: Which user story this task belongs to (e.g., US1, US2, US3)
- Include exact file paths in descriptions

## Path Conventions

- **Firmware**: `firmware/include/` for headers, `firmware/src/` for implementation
- Based on plan.md structure for 005-mqtt-cmg-stabilization

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Project initialization and dependency configuration

- [x] T001 Add ESP32Servo library dependency to firmware/platformio.ini
- [x] T002 [P] Update firmware/include/config.example.h with MQTT keep-alive, buffer size, and publish rate settings
- [x] T003 [P] Update firmware/include/config.example.h with CMG motor configuration (ESC_PIN, ESC_FREQ_HZ, ESC_MIN_US, ESC_MAX_US, ESC_RAMP_TIME_MS)
- [x] T004 [P] Update firmware/include/config.example.h with gimbal servo configuration (SERVO_PITCH_PIN, SERVO_YAW_PIN, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Core infrastructure that MUST be complete before ANY user story can be implemented

**⚠️ CRITICAL**: No user story work can begin until this phase is complete

- [x] T005 Create firmware/include/message_buffer.h with BufferedMessage struct and circular buffer API (init, add, remove, count, is_full, is_empty, drain)
- [x] T006 Implement firmware/src/message_buffer.cpp with circular buffer logic for 500 samples
- [x] T007 [P] Create firmware/include/mqtt_client.h with MQTTClientState struct and API (init, connect, disconnect, publish, subscribe, loop, is_connected)
- [x] T008 Create firmware/src/mqtt_client.cpp with PubSubClient initialization, connection management, and keep-alive (15 seconds)

**Checkpoint**: Foundation ready - user story implementation can now begin in parallel

---

## Phase 3: User Story 1 - Real-Time Sensor Data Transmission (Priority: P1) 🎯 MVP

**Goal**: Device continuously transmits sensor data to MQTT broker at 100Hz

**Independent Test**: Connect device to broker, verify sensor data arrives at tremo/sensors topic at 100 messages/second with correct JSON format

### Implementation for User Story 1

- [x] T009 [US1] Add JSON message formatting function to firmware/src/mqtt_client.cpp using ArduinoJson (compact format: ts, id, a, g, m, f, o)
- [x] T010 [US1] Implement mqtt_publish_sensor_data() in firmware/src/mqtt_client.cpp with QoS 1 to tremo/sensors topic
- [x] T011 [US1] Add 100Hz publish timer logic to firmware/src/mqtt_client.cpp (10ms interval between publishes)
- [x] T012 [US1] Integrate MQTT initialization into setup() in firmware/src/main.cpp
- [x] T013 [US1] Add mqtt_loop() call and publish trigger to loop() in firmware/src/main.cpp (using existing FullSensorData)
- [x] T014 [US1] Add connection status LED indication to firmware/src/main.cpp (using existing led_status module)

**Checkpoint**: Device publishes sensor data at 100Hz when connected - User Story 1 complete

---

## Phase 4: User Story 2 - Network Resilience with Local Buffering (Priority: P1)

**Goal**: Sensor data is buffered locally during network outages and batch-published on reconnection

**Independent Test**: Disconnect network during operation, verify data is buffered (up to 500 samples), reconnect and verify buffered data is transmitted before resuming real-time

### Implementation for User Story 2

- [x] T015 [US2] Add buffer integration to mqtt_publish_sensor_data() in firmware/src/mqtt_client.cpp (buffer when disconnected)
- [x] T016 [US2] Implement buffer_drain() in firmware/src/message_buffer.cpp for batch publishing buffered messages
- [x] T017 [US2] Add reconnection callback with buffer drain to firmware/src/mqtt_client.cpp (drain before resuming real-time)
- [x] T018 [US2] Implement exponential backoff with jitter for reconnection attempts in firmware/src/mqtt_client.cpp
- [x] T019 [US2] Add buffer count to device_state.buffered_count in firmware/src/main.cpp for status reporting

**Checkpoint**: Device buffers data during outages and recovers gracefully - User Story 2 complete

---

## Phase 5: User Story 3 - Remote Command Reception (Priority: P2)

**Goal**: Device receives and processes remote commands (OTA, calibration, mode change) via MQTT

**Independent Test**: Publish commands to tremo/commands topic, verify device responds appropriately (enters calibration mode, changes operating mode)

### Implementation for User Story 3

- [x] T020 [US3] Add command message parsing to firmware/src/mqtt_client.cpp using ArduinoJson (cmd, params fields)
- [x] T021 [US3] Implement mqtt_subscribe_commands() in firmware/src/mqtt_client.cpp for tremo/commands topic
- [x] T022 [US3] Implement command callback handler in firmware/src/mqtt_client.cpp (switch on cmd type)
- [x] T023 [US3] Add OTA trigger command handler in firmware/src/mqtt_client.cpp (call existing OTA module or set flag)
- [x] T024 [US3] Add calibration command handler in firmware/src/mqtt_client.cpp (trigger calibration_gyro/mag/flex from calibration module)
- [x] T025 [US3] Add mode change command handler in firmware/src/mqtt_client.cpp (set device_state mode: normal/standby/diagnostic)
- [x] T026 [US3] Subscribe to tremo/status for heartbeat acknowledgments in firmware/src/mqtt_client.cpp
- [x] T027 [US3] Implement status message publishing to tremo/status/{device_id} (every 10 seconds) in firmware/src/mqtt_client.cpp

**Checkpoint**: Device responds to remote commands - User Story 3 complete

---

## Phase 6: User Story 4 - CMG Motor Stabilization Control (Priority: P2)

**Goal**: Brushless motor controlled via ESC with soft start/stop for smooth acceleration/deceleration

**Independent Test**: Command motor start, verify 3-second ramp to target speed; command stop, verify 3-second ramp down without current spikes

### Implementation for User Story 4

- [x] T028 [P] [US4] Create firmware/include/cmg_motor.h with CMGMotorState struct and API (init, start, stop, set_speed, update, get_state)
- [x] T029 [US4] Implement LEDC PWM setup for ESC in firmware/src/cmg_motor.cpp (50Hz, 16-bit resolution, GPIO 13)
- [x] T030 [US4] Implement soft start ramp logic in firmware/src/cmg_motor.cpp (3 second linear ramp from 1000µs to target)
- [x] T031 [US4] Implement soft stop ramp logic in firmware/src/cmg_motor.cpp (3 second linear ramp to 1000µs)
- [x] T032 [US4] Implement motor_update() tick function in firmware/src/cmg_motor.cpp (call every 30ms during ramping)
- [x] T033 [US4] Add motor initialization to setup() in firmware/src/main.cpp
- [x] T034 [US4] Add motor_update() call to loop() in firmware/src/main.cpp

**Checkpoint**: Motor starts/stops smoothly with soft ramping - User Story 4 complete

---

## Phase 7: User Story 5 - Gimbal Servo Orientation Control (Priority: P3)

**Goal**: Two gimbal servos controlled with software limits for CMG orientation adjustment

**Independent Test**: Command servo positions, verify smooth movement to target angles within configured min/max limits

### Implementation for User Story 5

- [x] T035 [P] [US5] Create firmware/include/cmg_gimbal.h with GimbalServoState struct and API (init, set_pitch, set_yaw, set_position, update, get_state)
- [x] T036 [US5] Implement ESP32Servo initialization for 2 channels in firmware/src/cmg_gimbal.cpp (GPIO 14 pitch, GPIO 15 yaw)
- [x] T037 [US5] Implement software angle limits in firmware/src/cmg_gimbal.cpp (constrain to SERVO_MIN_ANGLE, SERVO_MAX_ANGLE)
- [x] T038 [US5] Implement smooth movement with rate limiting in firmware/src/cmg_gimbal.cpp (incremental angle changes)
- [x] T039 [US5] Implement gimbal_update() tick function in firmware/src/cmg_gimbal.cpp (call every 20ms)
- [x] T040 [US5] Add gimbal initialization to setup() in firmware/src/main.cpp
- [x] T041 [US5] Add gimbal_update() call to loop() in firmware/src/main.cpp

**Checkpoint**: Gimbal servos move smoothly within limits - User Story 5 complete

---

## Phase 8: Polish & Cross-Cutting Concerns

**Purpose**: Integration, documentation, and final validation

- [x] T042 [P] Add motor and gimbal status to status message in firmware/src/mqtt_client.cpp (motor.on, motor.spd, gimbal.p, gimbal.y)
- [x] T043 [P] Add remote motor control commands (motor_start, motor_stop, motor_speed) to command handler in firmware/src/mqtt_client.cpp
- [x] T044 [P] Add remote gimbal control commands (gimbal_pitch, gimbal_yaw, gimbal_position) to command handler in firmware/src/mqtt_client.cpp
- [x] T045 Add Doxygen documentation headers to all new header files (mqtt_client.h, message_buffer.h, cmg_motor.h, cmg_gimbal.h)
- [ ] T046 Run quickstart.md validation: verify MQTT connection, sensor publishing, command reception, motor control, gimbal control
- [x] T047 Update firmware/README.md with MQTT and CMG module documentation

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies - can start immediately
- **Foundational (Phase 2)**: Depends on Setup completion - BLOCKS all user stories
- **User Stories (Phase 3-7)**: All depend on Foundational phase completion
  - US1 and US2 are both P1 priority but US2 depends on US1 publishing logic
  - US3, US4, US5 can proceed in parallel after US1/US2
- **Polish (Phase 8)**: Depends on all user stories being complete

### User Story Dependencies

| Story | Priority | Depends On | Can Parallelize With |
|-------|----------|------------|---------------------|
| US1 - Real-Time Transmission | P1 | Foundational | - |
| US2 - Network Resilience | P1 | US1 (publish logic) | - |
| US3 - Remote Commands | P2 | Foundational | US4, US5 |
| US4 - CMG Motor | P2 | Foundational | US3, US5 |
| US5 - Gimbal Servo | P3 | Foundational | US3, US4 |

### Within Each User Story

- Header files before implementation files
- Core implementation before integration with main.cpp
- Story complete before moving to next priority

### Parallel Opportunities

**Phase 1 (Setup)**:
- T002, T003, T004 can run in parallel (different config sections)

**Phase 2 (Foundational)**:
- T005/T006 (buffer) can run in parallel with T007/T008 (mqtt_client)

**Phase 6-7 (US4/US5)**:
- T028 (cmg_motor.h) can run in parallel with T035 (cmg_gimbal.h)
- Motor and gimbal stories are independent and can be developed in parallel

**Phase 8 (Polish)**:
- T042, T043, T044 can run in parallel (different sections of mqtt_client.cpp)

---

## Parallel Example: Setup Phase

```bash
# Launch all config updates together:
Task: "Update config.example.h with MQTT keep-alive settings"
Task: "Update config.example.h with CMG motor configuration"
Task: "Update config.example.h with gimbal servo configuration"
```

## Parallel Example: Foundational Phase

```bash
# Launch buffer and MQTT modules in parallel:
Task: "Create message_buffer.h"
Task: "Implement message_buffer.cpp"
# In parallel:
Task: "Create mqtt_client.h"
Task: "Implement mqtt_client.cpp"
```

## Parallel Example: US4 & US5

```bash
# After Foundational complete, launch motor and gimbal in parallel:
# Developer A:
Task: "Create cmg_motor.h"
Task: "Implement cmg_motor.cpp"

# Developer B (simultaneously):
Task: "Create cmg_gimbal.h"
Task: "Implement cmg_gimbal.cpp"
```

---

## Implementation Strategy

### MVP First (User Stories 1 & 2 Only)

1. Complete Phase 1: Setup
2. Complete Phase 2: Foundational (CRITICAL - blocks all stories)
3. Complete Phase 3: User Story 1 (real-time transmission)
4. Complete Phase 4: User Story 2 (network resilience)
5. **STOP and VALIDATE**: Test sensor publishing and buffering independently
6. Deploy/demo if ready - device can transmit and recover from outages

### Incremental Delivery

1. Complete Setup + Foundational → Foundation ready
2. Add User Story 1 → Test independently → **MVP: Device transmits data**
3. Add User Story 2 → Test independently → **Enhanced: Network resilient**
4. Add User Story 3 → Test independently → **Feature: Remote management**
5. Add User Story 4 → Test independently → **Feature: Motor control**
6. Add User Story 5 → Test independently → **Feature: Gimbal control**
7. Complete Polish → **Production ready**

### Suggested MVP Scope

**MVP = Phase 1 + Phase 2 + Phase 3 (US1) + Phase 4 (US2)**
- Total tasks: T001-T019 (19 tasks)
- Delivers: Real-time sensor transmission with network resilience
- Can be tested end-to-end with just an MQTT broker

---

## Notes

- [P] tasks = different files, no dependencies
- [Story] label maps task to specific user story for traceability
- Each user story is independently completable and testable
- Commit after each task or logical group
- Stop at any checkpoint to validate story independently
- Memory budget: ~31KB new RAM usage (within ESP32 320KB capacity)
