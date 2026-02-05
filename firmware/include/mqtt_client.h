/**
 * @file mqtt_client.h
 * @brief MQTT client for sensor data transmission and command reception
 *
 * Provides MQTT connectivity for real-time sensor data publishing (100Hz),
 * offline buffering during network outages, and remote command handling.
 */

#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <stdint.h>
#include <stdbool.h>
#include "imu_types.h"
#include "message_buffer.h"

// ============================================================================
// Configuration Defaults
// ============================================================================

#ifndef MQTT_KEEP_ALIVE_SEC
#define MQTT_KEEP_ALIVE_SEC 15
#endif

#ifndef MQTT_BUFFER_SIZE
#define MQTT_BUFFER_SIZE 256
#endif

#ifndef MQTT_PUBLISH_RATE_HZ
#define MQTT_PUBLISH_RATE_HZ 100
#endif

// ============================================================================
// Data Structures
// ============================================================================

/**
 * @brief MQTT client connection state
 */
enum MQTTState {
    MQTT_DISCONNECTED = 0,   ///< Not connected to broker
    MQTT_CONNECTING,         ///< Connection attempt in progress
    MQTT_CONNECTED,          ///< Connected, ready to publish
    MQTT_PUBLISHING          ///< Connected and actively publishing
};

/**
 * @brief Device operating mode (controlled via MQTT commands)
 */
enum DeviceMode {
    MODE_NORMAL = 0,         ///< Normal operation (publishing enabled)
    MODE_STANDBY,            ///< Standby (publishing paused, motor off)
    MODE_DIAGNOSTIC,         ///< Diagnostic mode (extended debug output)
    MODE_CALIBRATING         ///< Calibration in progress
};

/**
 * @brief MQTT client runtime state
 */
struct MQTTClientState {
    MQTTState state;             ///< Current connection state
    DeviceMode mode;             ///< Current operating mode
    uint64_t last_publish;       ///< Timestamp of last successful publish
    uint64_t last_status;        ///< Timestamp of last status message
    uint32_t reconnect_count;    ///< Number of reconnection attempts
    uint32_t backoff_ms;         ///< Current reconnection backoff delay
    uint32_t publish_count;      ///< Total messages published this session
    uint32_t buffer_high_water;  ///< Maximum buffer usage this session
    int8_t wifi_rssi;            ///< WiFi signal strength (dBm)
};

/**
 * @brief Command callback function type
 *
 * @param cmd Command string ("ota", "calibrate", "mode", etc.)
 * @param params JSON parameters string (may be NULL)
 */
typedef void (*MQTTCommandCallback)(const char* cmd, const char* params);

// ============================================================================
// Public API - Initialization
// ============================================================================

/**
 * @brief Initialize MQTT client
 *
 * Sets up PubSubClient with broker configuration from config.h.
 * Must be called after WiFi is connected.
 *
 * @return true if initialization successful
 */
bool mqtt_init();

/**
 * @brief Set command callback handler
 *
 * @param callback Function to call when commands are received
 */
void mqtt_set_command_callback(MQTTCommandCallback callback);

// ============================================================================
// Public API - Connection Management
// ============================================================================

/**
 * @brief Connect to MQTT broker
 *
 * Attempts connection with configured credentials.
 * Non-blocking - returns immediately if already connected.
 *
 * @return true if connected or connection initiated
 */
bool mqtt_connect();

/**
 * @brief Disconnect from MQTT broker
 */
void mqtt_disconnect();

/**
 * @brief Check if connected to broker
 *
 * @return true if currently connected
 */
bool mqtt_is_connected();

/**
 * @brief Get current MQTT state
 *
 * @return Pointer to MQTTClientState (read-only)
 */
const MQTTClientState* mqtt_get_state();

// ============================================================================
// Public API - Publishing
// ============================================================================

/**
 * @brief Publish sensor data to broker
 *
 * Formats sensor data as compact JSON and publishes to tremo/sensors topic.
 * If disconnected, buffers data for later transmission.
 *
 * @param data Pointer to full sensor data structure
 * @return true if published or buffered successfully
 */
bool mqtt_publish_sensor_data(const FullSensorData* data);

/**
 * @brief Publish device status to broker
 *
 * Publishes status message to tremo/status/{device_id} topic.
 * Should be called every 10 seconds.
 *
 * @return true if published successfully
 */
bool mqtt_publish_status();

// ============================================================================
// Public API - Subscriptions
// ============================================================================

/**
 * @brief Subscribe to command topic
 *
 * Subscribes to tremo/commands for remote control messages.
 *
 * @return true if subscription successful
 */
bool mqtt_subscribe_commands();

/**
 * @brief Subscribe to status/heartbeat topic
 *
 * Subscribes to tremo/status for heartbeat acknowledgments.
 *
 * @return true if subscription successful
 */
bool mqtt_subscribe_status();

// ============================================================================
// Public API - Main Loop
// ============================================================================

/**
 * @brief MQTT client loop - must be called regularly
 *
 * Handles connection management, reconnection with backoff,
 * buffer draining, and incoming message processing.
 * Call at least every 10ms for 100Hz operation.
 */
void mqtt_loop();

// ============================================================================
// Public API - Mode Control
// ============================================================================

/**
 * @brief Set device operating mode
 *
 * @param mode New operating mode
 */
void mqtt_set_mode(DeviceMode mode);

/**
 * @brief Get current device operating mode
 *
 * @return Current mode
 */
DeviceMode mqtt_get_mode();

#endif // MQTT_CLIENT_H
