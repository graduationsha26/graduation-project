# Feature Specification: MQTT Client & CMG Stabilization

**Feature Branch**: `005-mqtt-cmg-stabilization`
**Created**: 2026-02-05
**Status**: Draft
**Input**: User description: "MQTT Client with PubSubClient Setup, Message Formatting, Publish Loop, Subscribe Handlers and CMG Stabilization with Brushless Motor Driver and Gimbal Servo Control for ESP32 firmware"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Real-Time Sensor Data Transmission (Priority: P1)

As a monitoring system, the device continuously transmits sensor data (IMU and flex sensors) to the backend so that tremor patterns can be analyzed in real-time for patient monitoring.

**Why this priority**: Core data transmission is the foundation for all remote monitoring capabilities. Without reliable data flow, no analysis or feedback can occur.

**Independent Test**: Can be fully tested by connecting the device to a broker and verifying sensor data arrives at the expected topic at the specified rate.

**Acceptance Scenarios**:

1. **Given** the device is powered on and connected to WiFi, **When** the MQTT connection is established, **Then** sensor data messages are published to the designated topic at 100Hz (every 10ms)
2. **Given** sensor data is being published, **When** a message is examined, **Then** it contains timestamp, device identifier, 9 IMU axis values (accelerometer x/y/z, gyroscope x/y/z, magnetometer x/y/z), and 5 flex sensor values
3. **Given** the device is connected, **When** messages are published, **Then** delivery is confirmed with QoS 1 (at-least-once delivery)

---

### User Story 2 - Network Resilience with Local Buffering (Priority: P1)

As a device operating in real-world conditions, when network connectivity is lost, sensor data is buffered locally so that no critical measurements are lost during temporary outages.

**Why this priority**: Network reliability is unpredictable in medical/home environments. Data continuity is essential for accurate tremor analysis.

**Independent Test**: Can be tested by disconnecting network during operation and verifying data is buffered and transmitted after reconnection.

**Acceptance Scenarios**:

1. **Given** the device is publishing sensor data, **When** network connectivity is lost, **Then** sensor samples are stored in a local buffer (up to 500 samples)
2. **Given** the buffer contains stored samples, **When** network connectivity is restored, **Then** buffered data is batch-published to the broker before resuming real-time transmission
3. **Given** the buffer is full (500 samples), **When** a new sample arrives, **Then** the oldest sample is discarded to make room (circular buffer behavior)

---

### User Story 3 - Remote Command Reception (Priority: P2)

As a system administrator or clinician, remote commands can be sent to the device (OTA updates, calibration requests, mode changes) so that devices can be managed without physical access.

**Why this priority**: Remote management reduces maintenance burden and enables rapid deployment of updates or configuration changes across multiple devices.

**Independent Test**: Can be tested by publishing commands to the command topic and verifying the device responds appropriately.

**Acceptance Scenarios**:

1. **Given** the device is connected to the broker, **When** an OTA trigger command is received, **Then** the device initiates the firmware update process
2. **Given** the device is connected to the broker, **When** a calibration request command is received, **Then** the device enters calibration mode
3. **Given** the device is connected to the broker, **When** a mode change command is received, **Then** the device switches to the specified operating mode
4. **Given** the device is connected, **When** a heartbeat acknowledgment is received on the status topic, **Then** the device confirms it is responsive

---

### User Story 4 - CMG Motor Stabilization Control (Priority: P2)

As a wearable stabilization device, the brushless motor in the Control Moment Gyroscope (CMG) maintains a stable flywheel rotation so that angular momentum can be used for tremor compensation.

**Why this priority**: The CMG motor is the primary actuator for active tremor suppression. Proper motor control is essential for stabilization effectiveness.

**Independent Test**: Can be tested by commanding motor start/stop and verifying smooth acceleration/deceleration without current spikes.

**Acceptance Scenarios**:

1. **Given** the device is powered and motor is stopped, **When** motor start is commanded, **Then** the motor accelerates gradually (soft start) to the target speed
2. **Given** the motor is running, **When** motor stop is commanded, **Then** the motor decelerates gradually (soft stop) without abrupt current changes
3. **Given** the motor is running, **When** speed adjustment is needed, **Then** the ESC receives appropriate control signals to maintain the desired RPM

---

### User Story 5 - Gimbal Servo Orientation Control (Priority: P3)

As a stabilization system, the gimbal servos adjust the CMG orientation so that stabilization torque can be applied in the required direction to counteract tremors.

**Why this priority**: Gimbal control enables directional stabilization but depends on functional motor and sensor systems. Lower priority as it builds on P1/P2 capabilities.

**Independent Test**: Can be tested by commanding servo positions and verifying smooth movement to target angles.

**Acceptance Scenarios**:

1. **Given** the gimbal system is initialized, **When** an orientation command is issued, **Then** the servos move to the specified angles
2. **Given** the servos are moving, **When** the target position is reached, **Then** the servos hold position without jitter or drift

---

### Edge Cases

- What happens when the MQTT broker is unreachable at device startup?
  - Device retries connection with exponential backoff, continues buffering sensor data locally
- What happens when the local buffer overflows during extended network outage?
  - Oldest samples are discarded (circular buffer) to preserve most recent data
- What happens when an invalid command is received?
  - Command is logged and ignored; device continues normal operation
- What happens when ESC loses communication with the controller?
  - Motor maintains last commanded speed or safely decelerates to stop
- What happens when servo position exceeds mechanical limits?
  - Software limits prevent commands outside safe range; out-of-range commands are clamped

## Requirements *(mandatory)*

### Functional Requirements

**MQTT Client**

- **FR-001**: Device MUST establish connection to the MQTT broker using credentials from configuration storage
- **FR-002**: Device MUST use QoS 1 (at-least-once delivery) for all sensor data publications
- **FR-003**: Device MUST maintain broker connection with keep-alive interval of 15 seconds
- **FR-004**: Device MUST publish sensor data to `tremo/sensors` topic at 100Hz rate (10ms interval)
- **FR-005**: Sensor data messages MUST include: timestamp, device_id, 9 IMU axis values (accel x/y/z, gyro x/y/z, mag x/y/z), 5 flex sensor values
- **FR-006**: Device MUST buffer up to 500 sensor samples locally when network is unavailable
- **FR-007**: Device MUST batch-publish buffered data upon network reconnection before resuming real-time transmission
- **FR-008**: Device MUST subscribe to `tremo/commands` topic for receiving remote commands
- **FR-009**: Device MUST handle OTA trigger, calibration request, and mode change commands
- **FR-010**: Device MUST subscribe to `tremo/status` topic for heartbeat acknowledgments
- **FR-011**: Device MUST attempt broker reconnection with backoff strategy when connection is lost

**CMG Stabilization**

- **FR-012**: Device MUST control brushless motor via ESC with control signal frequency of 50Hz
- **FR-013**: Motor control signals MUST use pulse widths between 1000-2000 microseconds
- **FR-014**: Device MUST implement soft start to gradually accelerate motor from stop to target speed
- **FR-015**: Device MUST implement soft stop to gradually decelerate motor to avoid current spikes
- **FR-016**: Device MUST control 2 servo channels for gimbal orientation
- **FR-017**: Servo control MUST enforce software limits to prevent exceeding mechanical range

### Key Entities

- **Sensor Message**: A data packet containing timestamp, device identifier, IMU readings (9 axes), and flex sensor values (5 channels); transmitted to broker for analysis
- **Command Message**: A directive received from the broker containing command type (OTA, calibration, mode) and optional parameters
- **Local Buffer**: Circular storage holding sensor samples during network outages; capacity of 500 samples
- **Motor Controller**: Manages brushless motor speed through ESC signals; handles soft start/stop transitions
- **Gimbal Controller**: Manages two servo positions for CMG orientation; enforces position limits

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Sensor data is transmitted at 100Hz rate (100 messages per second) when network is available
- **SC-002**: Message delivery success rate exceeds 99% under normal network conditions
- **SC-003**: Device recovers from network outage and resumes transmission within 5 seconds of connectivity restoration
- **SC-004**: All buffered samples (up to 500) are successfully transmitted after reconnection
- **SC-005**: Remote commands are processed and acknowledged within 500ms of receipt
- **SC-006**: Motor reaches target speed within 3 seconds using soft start (no current spike exceeding 2x steady-state)
- **SC-007**: Motor stops completely within 3 seconds using soft stop (no abrupt deceleration)
- **SC-008**: Gimbal servos reach commanded position within 500ms with positioning accuracy of 1 degree

## Assumptions

- MQTT broker address, port, and credentials are pre-configured in device configuration storage
- WiFi connectivity is managed by a separate module (WiFiManager from 001-esp32-firmware)
- IMU and flex sensor reading modules are already implemented (from 002-imu-flex-sensors)
- ESC is pre-configured for standard PWM input (50Hz, 1000-2000us pulse width)
- Servos are standard hobby servos compatible with 50Hz PWM control
- Message compression uses a lightweight algorithm suitable for embedded systems (assumption: simple bit-packing or minimal JSON)
- Device has sufficient RAM to hold 500-sample circular buffer (estimated ~50KB for sensor data)
