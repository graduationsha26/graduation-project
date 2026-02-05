/**
 * @file main.cpp
 * @brief Main entry point for ESP32 Smart Glove Firmware
 *
 * Coordinates all subsystems including WiFi, sensors, MQTT, and LED status.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include "config.h"
#include "debug.h"
#include "types.h"
#include "led_status.h"
#include "imu.h"
#include "imu_types.h"
#include "fusion.h"
#include "flex.h"
#include "calibration.h"
#include "mqtt_client.h"
#include "message_buffer.h"
#include "cmg_motor.h"
#include "cmg_gimbal.h"

// ============================================================================
// Global State
// ============================================================================

DeviceState device_state;

// IMU data
CalibratedIMU imu_data;
Orientation orientation;
unsigned long last_imu_read = 0;

// Flex sensor data
FlexReading flex_data;
unsigned long last_flex_read = 0;

// Calibration data
IMUCalibration imu_calibration;

// Full sensor data
FullSensorData full_sensor_data;

// MQTT timing
unsigned long last_mqtt_publish = 0;

// WiFi Manager
WiFiManager wifiManager;

// Command handling flags
static bool g_ota_requested = false;
static bool g_calibration_requested = false;
static char g_calibration_type[16] = "";

// Motor timing
unsigned long last_motor_update = 0;

// Gimbal timing
unsigned long last_gimbal_update = 0;

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get combined sensor status
 *
 * Queries all sensor subsystems and combines their status into a single structure.
 *
 * @param status Pointer to SensorStatus structure to fill
 */
void sensor_get_status(SensorStatus* status) {
    if (!status) {
        return;
    }

    // Get IMU status
    imu_get_status(status);

    // Get flex sensor connection status
    flex_get_status(status->flexConnected);

    // Check calibration status
    status->gyroCalibrated = (imu_calibration.magic == CALIB_MAGIC) &&
                             (imu_calibration.gyroOffset[0] != 0.0f ||
                              imu_calibration.gyroOffset[1] != 0.0f ||
                              imu_calibration.gyroOffset[2] != 0.0f);

    status->magCalibrated = (imu_calibration.magic == CALIB_MAGIC) &&
                            (imu_calibration.magHardIron[0] != 0.0f ||
                             imu_calibration.magHardIron[1] != 0.0f ||
                             imu_calibration.magHardIron[2] != 0.0f);
}

/**
 * @brief Handle MQTT commands
 *
 * Called by MQTT client when a command is received.
 *
 * @param cmd Command string (e.g., "ota", "calibrate")
 * @param params JSON parameters string
 */
void handle_mqtt_command(const char* cmd, const char* params) {
    DEBUG_INFO_PRINTF("Command handler: %s", cmd);

    if (strcmp(cmd, "ota") == 0) {
        DEBUG_INFO_PRINT("OTA update requested");
        g_ota_requested = true;
        // OTA URL would be parsed from params if needed
    }
    else if (strcmp(cmd, "calibrate") == 0) {
        // Parse calibration type from params
        JsonDocument doc;
        if (deserializeJson(doc, params) == DeserializationError::Ok) {
            const char* type = doc["type"];
            if (type) {
                strncpy(g_calibration_type, type, sizeof(g_calibration_type) - 1);
                g_calibration_requested = true;
                mqtt_set_mode(MODE_CALIBRATING);
                DEBUG_INFO_PRINTF("Calibration requested: %s", type);
            }
        }
    }
    // Mode changes are handled internally by mqtt_client
}

// ============================================================================
// Setup Function
// ============================================================================

/**
 * @brief Initialize all subsystems
 *
 * Called once at boot. Initializes hardware and establishes connections.
 */
void setup() {
    // Initialize serial debug output
    debug_init();

    // Initialize LED status indication
    led_init();
    led_setup_mode();  // Show blue LED during initialization

    // Initialize device state
    device_state.connection_state = STATE_DISCONNECTED;
    device_state.last_successful_send = 0;
    device_state.buffered_count = 0;
    strncpy(device_state.firmware_version, FIRMWARE_VERSION, sizeof(device_state.firmware_version));
    device_state.uptime_ms = 0;
    device_state.battery_percent = 100;  // Assume full battery initially

    DEBUG_INFO_PRINT("Setup started");

    // Initialize WiFi with WiFiManager
    DEBUG_INFO_PRINT("Starting WiFi configuration...");
    wifiManager.setConfigPortalTimeout(180);  // 3 minute timeout
    if (wifiManager.autoConnect("TremoGlove-Setup")) {
        DEBUG_INFO_PRINT("WiFi connected successfully");
        DEBUG_INFO_PRINTF("IP Address: %s", WiFi.localIP().toString().c_str());
        device_state.connection_state = STATE_CONNECTED;
    } else {
        DEBUG_WARN_PRINT("WiFi connection failed, continuing offline");
        device_state.connection_state = STATE_DISCONNECTED;
    }

    // Initialize IMU
    if (imu_init()) {
        DEBUG_INFO_PRINT("IMU initialized successfully");

        // Initialize sensor fusion at 100Hz
        fusion_init(IMU_SAMPLE_RATE_HZ);

        led_online();  // Green LED indicates IMU ready
    } else {
        DEBUG_ERROR_PRINT("IMU initialization failed");
        led_error();  // Red LED indicates error
    }

    // Initialize flex sensors
    if (flex_init()) {
        DEBUG_INFO_PRINT("Flex sensors initialized successfully");
    } else {
        DEBUG_ERROR_PRINT("Flex sensor initialization failed");
    }

    // Initialize calibration module
    calibration_init();

    // Load calibration data from NVS
    if (calibration_has_data()) {
        if (calibration_load(&imu_calibration)) {
            DEBUG_INFO_PRINT("Calibration loaded from NVS");
        } else {
            DEBUG_WARN_PRINT("Failed to load calibration");
        }
    } else {
        // No calibration data exists - perform automatic gyro calibration
        DEBUG_INFO_PRINT("No calibration found, performing automatic gyro calibration");
        DEBUG_INFO_PRINT("Keep device STATIONARY for 5 seconds");

        led_setup_mode();  // Blue LED during calibration

        // Initialize calibration structure
        imu_calibration.magic = CALIB_MAGIC;
        imu_calibration.version = CALIB_VERSION;

        // Perform gyro calibration
        if (calibration_gyro(&imu_calibration, nullptr)) {
            DEBUG_INFO_PRINT("Gyro calibration complete");

            // Initialize magnetometer calibration to identity
            for (int i = 0; i < 3; i++) {
                imu_calibration.magHardIron[i] = 0.0f;
            }
            // Identity matrix
            for (int i = 0; i < 9; i++) {
                imu_calibration.magSoftIron[i] = (i % 4 == 0) ? 1.0f : 0.0f;
            }

            // Initialize flex calibration to defaults
            for (int i = 0; i < 5; i++) {
                imu_calibration.flexMin[i] = 1000;
                imu_calibration.flexMax[i] = 3000;
            }

            // Save calibration
            if (calibration_save(&imu_calibration)) {
                DEBUG_INFO_PRINT("Calibration saved to NVS");
            }
        }

        led_online();  // Back to green LED
    }

    // Initialize CMG motor control
    if (motor_init()) {
        DEBUG_INFO_PRINT("CMG motor initialized");
    } else {
        DEBUG_ERROR_PRINT("CMG motor initialization failed");
    }

    // Initialize CMG gimbal servos
    if (gimbal_init()) {
        DEBUG_INFO_PRINT("CMG gimbal initialized");
    } else {
        DEBUG_ERROR_PRINT("CMG gimbal initialization failed");
    }

    // Initialize MQTT client
    if (mqtt_init()) {
        DEBUG_INFO_PRINT("MQTT client initialized");

        // Set command callback handler
        mqtt_set_command_callback(handle_mqtt_command);

        // Attempt initial connection if WiFi is up
        if (WiFi.status() == WL_CONNECTED) {
            if (mqtt_connect()) {
                device_state.connection_state = STATE_ONLINE;
                led_online();  // Green LED for full connectivity
            }
        }
    } else {
        DEBUG_ERROR_PRINT("MQTT initialization failed");
    }

    DEBUG_INFO_PRINT("Setup complete");
}

// ============================================================================
// Main Loop
// ============================================================================

/**
 * @brief Main execution loop
 *
 * Called repeatedly. Handles sensor reading, data transmission, and
 * status updates.
 */
void loop() {
    // Update LED status
    led_update();

    // Update uptime
    device_state.uptime_ms = millis();

    // MQTT loop - handles connection, reconnection, and message processing
    mqtt_loop();

    // Update connection state based on MQTT status
    if (mqtt_is_connected()) {
        if (device_state.connection_state != STATE_ONLINE) {
            device_state.connection_state = STATE_ONLINE;
            led_online();
        }
    } else if (WiFi.status() == WL_CONNECTED) {
        if (device_state.connection_state == STATE_ONLINE) {
            device_state.connection_state = STATE_CONNECTED;
            led_connecting();  // Yellow/orange for WiFi only
        }
    } else {
        if (device_state.connection_state != STATE_DISCONNECTED) {
            device_state.connection_state = STATE_DISCONNECTED;
            led_error();
        }
    }

    // Update buffer count in device state
    device_state.buffered_count = buffer_count();

    // Read IMU at 100Hz (every 10ms)
    unsigned long current_time = millis();
    if (current_time - last_imu_read >= 10) {
        last_imu_read = current_time;

        if (imu_read(&imu_data)) {
            // Apply calibration
            imu_apply_gyro_calibration(&imu_data, &imu_calibration);
            imu_apply_mag_calibration(&imu_data, &imu_calibration);

            // Update sensor fusion
            fusion_update(&imu_data);

            // Get orientation
            fusion_get_orientation(&orientation);

            // T070-T071: Populate full sensor data structure
            full_sensor_data.timestamp = millis();
            full_sensor_data.imu = imu_data;
            full_sensor_data.orientation = orientation;

            // Debug output (can be disabled in production)
            #if DEBUG_LEVEL >= DEBUG_DEBUG
            static uint8_t print_counter = 0;
            if (++print_counter >= 100) {  // Print every second (100 samples)
                print_counter = 0;
                DEBUG_DEBUG_PRINTF("IMU: a=[%.2f,%.2f,%.2f]g g=[%.1f,%.1f,%.1f]dps m=[%.1f,%.1f,%.1f]uT T=%.1fC",
                    imu_data.accel[0], imu_data.accel[1], imu_data.accel[2],
                    imu_data.gyro[0], imu_data.gyro[1], imu_data.gyro[2],
                    imu_data.mag[0], imu_data.mag[1], imu_data.mag[2],
                    imu_data.temperature);
                DEBUG_DEBUG_PRINTF("Orientation: roll=%.1f pitch=%.1f yaw=%.1f",
                    orientation.roll, orientation.pitch, orientation.yaw);
            }
            #endif
        }
    }

    // Read flex sensors at 50Hz (every 20ms)
    if (current_time - last_flex_read >= 20) {
        last_flex_read = current_time;

        if (flex_read_all(&flex_data)) {
            // Apply calibration
            flex_apply_calibration(&flex_data, &imu_calibration);

            // T070: Add flex data to full sensor structure
            full_sensor_data.flex = flex_data;

            // Debug output (can be disabled in production)
            #if DEBUG_LEVEL >= DEBUG_DEBUG
            static uint8_t flex_print_counter = 0;
            if (++flex_print_counter >= 50) {  // Print every second (50 samples)
                flex_print_counter = 0;
                DEBUG_DEBUG_PRINTF("Flex: raw=[%d,%d,%d,%d,%d] percent=[%d%%,%d%%,%d%%,%d%%,%d%%]",
                    flex_data.raw[0], flex_data.raw[1], flex_data.raw[2], flex_data.raw[3], flex_data.raw[4],
                    flex_data.percent[0], flex_data.percent[1], flex_data.percent[2], flex_data.percent[3], flex_data.percent[4]);
            }
            #endif
        }
    }

    // MQTT publishing at 100Hz (synced with IMU read)
    if (current_time - last_mqtt_publish >= 10) {
        last_mqtt_publish = current_time;
        mqtt_publish_sensor_data(&full_sensor_data);
    }

    // Handle calibration requests
    if (g_calibration_requested) {
        g_calibration_requested = false;
        led_setup_mode();  // Blue LED during calibration

        if (strcmp(g_calibration_type, "gyro") == 0) {
            DEBUG_INFO_PRINT("Starting gyro calibration...");
            if (calibration_gyro(&imu_calibration, nullptr)) {
                calibration_save(&imu_calibration);
                DEBUG_INFO_PRINT("Gyro calibration complete");
            }
        } else if (strcmp(g_calibration_type, "mag") == 0) {
            DEBUG_INFO_PRINT("Magnetometer calibration not implemented yet");
            // Would call calibration_mag() when implemented
        } else if (strcmp(g_calibration_type, "flex") == 0) {
            DEBUG_INFO_PRINT("Flex calibration not implemented yet");
            // Would call calibration_flex() when implemented
        }

        mqtt_set_mode(MODE_NORMAL);
        led_online();
    }

    // Handle OTA requests
    if (g_ota_requested) {
        g_ota_requested = false;
        DEBUG_INFO_PRINT("OTA update handling not implemented yet");
        // Would initiate OTA update process here
    }

    // Update CMG motor (handles ramping)
    if (current_time - last_motor_update >= ESC_RAMP_STEP_MS) {
        last_motor_update = current_time;
        motor_update();
    }

    // Update CMG gimbal (handles smooth movement)
    if (current_time - last_gimbal_update >= SERVO_UPDATE_RATE_MS) {
        last_gimbal_update = current_time;
        gimbal_update();
    }

    // Small delay to prevent tight loop (but not blocking MQTT)
    delay(1);
}
