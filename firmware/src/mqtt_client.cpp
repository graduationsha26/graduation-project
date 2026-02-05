/**
 * @file mqtt_client.cpp
 * @brief MQTT client implementation for ESP32 Smart Glove
 *
 * Implements MQTT connectivity using PubSubClient library with:
 * - 100Hz sensor data publishing to tremo/sensors
 * - Offline buffering during network outages (500 samples)
 * - Remote command reception from tremo/commands
 * - Status reporting to tremo/status/{device_id}
 * - Exponential backoff reconnection strategy
 */

#include "mqtt_client.h"
#include "config.h"
#include "debug.h"
#include "message_buffer.h"
#include "cmg_motor.h"
#include "cmg_gimbal.h"

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// ============================================================================
// Constants
// ============================================================================

static const uint32_t INITIAL_BACKOFF_MS = 1000;
static const uint32_t MAX_BACKOFF_MS = 30000;
static const uint32_t STATUS_INTERVAL_MS = 10000;  // 10 seconds
static const uint32_t PUBLISH_INTERVAL_MS = 1000 / MQTT_PUBLISH_RATE_HZ;  // 10ms for 100Hz

// ============================================================================
// Static Variables
// ============================================================================

static WiFiClient g_wifi_client;
static PubSubClient g_mqtt_client(g_wifi_client);
static MQTTClientState g_state;
static MQTTCommandCallback g_command_callback = nullptr;
static unsigned long g_last_reconnect_attempt = 0;
static unsigned long g_last_publish_time = 0;
static char g_status_topic[64];  // tremo/status/{device_id}

// ============================================================================
// Forward Declarations
// ============================================================================

static void mqtt_callback(char* topic, byte* payload, unsigned int length);
static void handle_command(const char* payload, unsigned int length);
static bool drain_buffer();
static void format_sensor_json(const FullSensorData* data, char* buffer, size_t size);
static void format_buffered_json(const BufferedMessage* msg, char* buffer, size_t size);

// ============================================================================
// Initialization
// ============================================================================

bool mqtt_init() {
    // Initialize state
    g_state.state = MQTT_DISCONNECTED;
    g_state.mode = MODE_NORMAL;
    g_state.last_publish = 0;
    g_state.last_status = 0;
    g_state.reconnect_count = 0;
    g_state.backoff_ms = INITIAL_BACKOFF_MS;
    g_state.publish_count = 0;
    g_state.buffer_high_water = 0;
    g_state.wifi_rssi = 0;

    // Initialize buffer
    buffer_init();

    // Build status topic with device ID
    snprintf(g_status_topic, sizeof(g_status_topic), "%s/%s", MQTT_TOPIC_STATUS, DEVICE_ID);

    // Configure MQTT client
    g_mqtt_client.setServer(MQTT_BROKER, MQTT_PORT);
    g_mqtt_client.setKeepAlive(MQTT_KEEP_ALIVE_SEC);
    g_mqtt_client.setBufferSize(MQTT_BUFFER_SIZE);
    g_mqtt_client.setCallback(mqtt_callback);

    DEBUG_INFO_PRINT("MQTT client initialized");
    DEBUG_INFO_PRINTF("  Broker: %s:%d", MQTT_BROKER, MQTT_PORT);
    DEBUG_INFO_PRINTF("  Keep-alive: %d seconds", MQTT_KEEP_ALIVE_SEC);
    DEBUG_INFO_PRINTF("  Publish rate: %d Hz", MQTT_PUBLISH_RATE_HZ);

    return true;
}

void mqtt_set_command_callback(MQTTCommandCallback callback) {
    g_command_callback = callback;
}

// ============================================================================
// Connection Management
// ============================================================================

bool mqtt_connect() {
    if (g_mqtt_client.connected()) {
        return true;
    }

    if (WiFi.status() != WL_CONNECTED) {
        DEBUG_WARN_PRINT("MQTT: WiFi not connected");
        return false;
    }

    g_state.state = MQTT_CONNECTING;
    DEBUG_INFO_PRINTF("MQTT: Connecting to %s:%d...", MQTT_BROKER, MQTT_PORT);

    bool connected;
    if (strlen(MQTT_USER) > 0) {
        connected = g_mqtt_client.connect(DEVICE_ID, MQTT_USER, MQTT_PASS);
    } else {
        connected = g_mqtt_client.connect(DEVICE_ID);
    }

    if (connected) {
        g_state.state = MQTT_CONNECTED;
        g_state.backoff_ms = INITIAL_BACKOFF_MS;  // Reset backoff on success
        DEBUG_INFO_PRINT("MQTT: Connected successfully");

        // Subscribe to topics
        mqtt_subscribe_commands();
        mqtt_subscribe_status();

        // Drain any buffered messages
        if (!buffer_is_empty()) {
            DEBUG_INFO_PRINTF("MQTT: Draining %d buffered messages", buffer_count());
            drain_buffer();
        }

        return true;
    } else {
        g_state.state = MQTT_DISCONNECTED;
        g_state.reconnect_count++;
        DEBUG_WARN_PRINTF("MQTT: Connection failed, rc=%d", g_mqtt_client.state());
        return false;
    }
}

void mqtt_disconnect() {
    if (g_mqtt_client.connected()) {
        g_mqtt_client.disconnect();
    }
    g_state.state = MQTT_DISCONNECTED;
    DEBUG_INFO_PRINT("MQTT: Disconnected");
}

bool mqtt_is_connected() {
    return g_mqtt_client.connected();
}

const MQTTClientState* mqtt_get_state() {
    // Update RSSI
    if (WiFi.status() == WL_CONNECTED) {
        g_state.wifi_rssi = WiFi.RSSI();
    }
    return &g_state;
}

// ============================================================================
// Publishing
// ============================================================================

bool mqtt_publish_sensor_data(const FullSensorData* data) {
    if (!data) {
        return false;
    }

    // Check rate limiting
    unsigned long now = millis();
    if (now - g_last_publish_time < PUBLISH_INTERVAL_MS) {
        return true;  // Skip this publish, not an error
    }

    // Respect operating mode
    if (g_state.mode == MODE_STANDBY) {
        return true;  // Publishing paused in standby
    }

    // If not connected, buffer the data
    if (!mqtt_is_connected()) {
        BufferedMessage msg;
        msg.timestamp = data->timestamp;
        for (int i = 0; i < 3; i++) {
            msg.accel[i] = data->imu.accel[i];
            msg.gyro[i] = data->imu.gyro[i];
            msg.mag[i] = data->imu.mag[i];
            msg.orientation[i] = (i == 0) ? data->orientation.roll :
                                 (i == 1) ? data->orientation.pitch :
                                            data->orientation.yaw;
        }
        for (int i = 0; i < 5; i++) {
            msg.flex[i] = data->flex.percent[i];
        }

        buffer_add(&msg);

        // Track high water mark
        uint16_t count = buffer_count();
        if (count > g_state.buffer_high_water) {
            g_state.buffer_high_water = count;
        }

        return true;  // Buffered successfully
    }

    // Format and publish
    char json_buffer[MQTT_BUFFER_SIZE];
    format_sensor_json(data, json_buffer, sizeof(json_buffer));

    if (g_mqtt_client.publish(MQTT_TOPIC_SENSORS, json_buffer, false)) {
        g_state.last_publish = now;
        g_state.publish_count++;
        g_last_publish_time = now;
        g_state.state = MQTT_PUBLISHING;
        return true;
    } else {
        DEBUG_WARN_PRINT("MQTT: Publish failed");
        return false;
    }
}

bool mqtt_publish_status() {
    if (!mqtt_is_connected()) {
        return false;
    }

    // Build status JSON
    JsonDocument doc;
    doc["id"] = DEVICE_ID;
    doc["fw"] = FIRMWARE_VERSION;
    doc["up"] = millis() / 1000;  // Uptime in seconds
    doc["buf"] = buffer_count();
    doc["rssi"] = WiFi.RSSI();

    // Mode string
    const char* mode_str;
    switch (g_state.mode) {
        case MODE_STANDBY:    mode_str = "standby"; break;
        case MODE_DIAGNOSTIC: mode_str = "diagnostic"; break;
        case MODE_CALIBRATING: mode_str = "calibrating"; break;
        default:              mode_str = "normal"; break;
    }
    doc["mode"] = mode_str;

    // Motor status
    const CMGMotorState* motor = motor_get_state();
    JsonObject motor_obj = doc["motor"].to<JsonObject>();
    motor_obj["on"] = motor->enabled;
    motor_obj["spd"] = motor->current_us;

    // Gimbal status
    const GimbalServoState* gimbal = gimbal_get_state();
    JsonObject gimbal_obj = doc["gimbal"].to<JsonObject>();
    gimbal_obj["p"] = gimbal->current_angle[AXIS_PITCH];
    gimbal_obj["y"] = gimbal->current_angle[AXIS_YAW];

    // Serialize
    char json_buffer[256];
    serializeJson(doc, json_buffer, sizeof(json_buffer));

    if (g_mqtt_client.publish(g_status_topic, json_buffer, false)) {
        g_state.last_status = millis();
        return true;
    }
    return false;
}

// ============================================================================
// Subscriptions
// ============================================================================

bool mqtt_subscribe_commands() {
    if (!mqtt_is_connected()) {
        return false;
    }

    if (g_mqtt_client.subscribe(MQTT_TOPIC_COMMANDS, 1)) {  // QoS 1
        DEBUG_INFO_PRINTF("MQTT: Subscribed to %s", MQTT_TOPIC_COMMANDS);
        return true;
    }
    DEBUG_WARN_PRINTF("MQTT: Failed to subscribe to %s", MQTT_TOPIC_COMMANDS);
    return false;
}

bool mqtt_subscribe_status() {
    if (!mqtt_is_connected()) {
        return false;
    }

    if (g_mqtt_client.subscribe(MQTT_TOPIC_STATUS, 0)) {  // QoS 0 for heartbeat
        DEBUG_INFO_PRINTF("MQTT: Subscribed to %s", MQTT_TOPIC_STATUS);
        return true;
    }
    DEBUG_WARN_PRINTF("MQTT: Failed to subscribe to %s", MQTT_TOPIC_STATUS);
    return false;
}

// ============================================================================
// Main Loop
// ============================================================================

void mqtt_loop() {
    unsigned long now = millis();

    // Update WiFi RSSI
    if (WiFi.status() == WL_CONNECTED) {
        g_state.wifi_rssi = WiFi.RSSI();
    }

    // Handle reconnection with exponential backoff
    if (!g_mqtt_client.connected()) {
        if (g_state.state != MQTT_DISCONNECTED) {
            g_state.state = MQTT_DISCONNECTED;
            DEBUG_WARN_PRINT("MQTT: Connection lost");
        }

        // Check if it's time to retry
        if (now - g_last_reconnect_attempt >= g_state.backoff_ms) {
            g_last_reconnect_attempt = now;

            if (mqtt_connect()) {
                // Success - backoff is reset in mqtt_connect()
            } else {
                // Failed - increase backoff with jitter
                g_state.backoff_ms = min(g_state.backoff_ms * 2, MAX_BACKOFF_MS);
                g_state.backoff_ms += random(0, 500);  // Add jitter
                DEBUG_INFO_PRINTF("MQTT: Next retry in %d ms", g_state.backoff_ms);
            }
        }
        return;
    }

    // Process incoming messages
    g_mqtt_client.loop();

    // Publish status periodically
    if (now - g_state.last_status >= STATUS_INTERVAL_MS) {
        mqtt_publish_status();
    }
}

// ============================================================================
// Mode Control
// ============================================================================

void mqtt_set_mode(DeviceMode mode) {
    if (g_state.mode != mode) {
        DEBUG_INFO_PRINTF("MQTT: Mode changed to %d", mode);
        g_state.mode = mode;
    }
}

DeviceMode mqtt_get_mode() {
    return g_state.mode;
}

// ============================================================================
// Internal Functions
// ============================================================================

/**
 * @brief MQTT message callback
 */
static void mqtt_callback(char* topic, byte* payload, unsigned int length) {
    DEBUG_DEBUG_PRINTF("MQTT: Received on %s (%d bytes)", topic, length);

    if (strcmp(topic, MQTT_TOPIC_COMMANDS) == 0) {
        handle_command((const char*)payload, length);
    } else if (strcmp(topic, MQTT_TOPIC_STATUS) == 0) {
        // Heartbeat acknowledgment - just log
        DEBUG_DEBUG_PRINT("MQTT: Heartbeat ACK received");
    }
}

/**
 * @brief Handle incoming command message
 */
static void handle_command(const char* payload, unsigned int length) {
    // Parse JSON
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload, length);

    if (error) {
        DEBUG_WARN_PRINTF("MQTT: Command parse error: %s", error.c_str());
        return;
    }

    const char* cmd = doc["cmd"];
    if (!cmd) {
        DEBUG_WARN_PRINT("MQTT: Command missing 'cmd' field");
        return;
    }

    DEBUG_INFO_PRINTF("MQTT: Command received: %s", cmd);

    // Handle built-in commands
    if (strcmp(cmd, "mode") == 0) {
        const char* mode = doc["params"]["mode"];
        if (mode) {
            if (strcmp(mode, "standby") == 0) {
                mqtt_set_mode(MODE_STANDBY);
                motor_stop();  // Stop motor in standby
            } else if (strcmp(mode, "diagnostic") == 0) {
                mqtt_set_mode(MODE_DIAGNOSTIC);
            } else if (strcmp(mode, "normal") == 0) {
                mqtt_set_mode(MODE_NORMAL);
            }
        }
    }
    // Motor commands
    else if (strcmp(cmd, "motor_start") == 0) {
        DEBUG_INFO_PRINT("Motor start command received");
        motor_start();
    }
    else if (strcmp(cmd, "motor_stop") == 0) {
        DEBUG_INFO_PRINT("Motor stop command received");
        motor_stop();
    }
    else if (strcmp(cmd, "motor_speed") == 0) {
        int speed = doc["params"]["speed"] | -1;
        if (speed >= 0 && speed <= 100) {
            DEBUG_INFO_PRINTF("Motor speed command: %d%%", speed);
            motor_set_speed_percent((uint8_t)speed);
        }
    }
    // Gimbal commands
    else if (strcmp(cmd, "gimbal_pitch") == 0) {
        float angle = doc["params"]["angle"] | 0.0f;
        DEBUG_INFO_PRINTF("Gimbal pitch command: %.1f", angle);
        gimbal_set_pitch(angle);
    }
    else if (strcmp(cmd, "gimbal_yaw") == 0) {
        float angle = doc["params"]["angle"] | 0.0f;
        DEBUG_INFO_PRINTF("Gimbal yaw command: %.1f", angle);
        gimbal_set_yaw(angle);
    }
    else if (strcmp(cmd, "gimbal_position") == 0) {
        float pitch = doc["params"]["pitch"] | 0.0f;
        float yaw = doc["params"]["yaw"] | 0.0f;
        DEBUG_INFO_PRINTF("Gimbal position command: pitch=%.1f, yaw=%.1f", pitch, yaw);
        gimbal_set_position(pitch, yaw);
    }
    else if (strcmp(cmd, "gimbal_center") == 0) {
        DEBUG_INFO_PRINT("Gimbal center command received");
        gimbal_center();
    }

    // Forward to external callback if set
    if (g_command_callback) {
        // Extract params as string for callback
        char params_str[128] = "";
        if (doc["params"].is<JsonObject>()) {
            serializeJson(doc["params"], params_str, sizeof(params_str));
        }
        g_command_callback(cmd, params_str);
    }
}

/**
 * @brief Drain buffered messages after reconnection
 */
static bool drain_buffer() {
    BufferedMessage msg;
    char json_buffer[MQTT_BUFFER_SIZE];
    uint16_t drained = 0;

    while (buffer_remove(&msg)) {
        format_buffered_json(&msg, json_buffer, sizeof(json_buffer));

        if (!g_mqtt_client.publish(MQTT_TOPIC_SENSORS, json_buffer, false)) {
            DEBUG_WARN_PRINT("MQTT: Buffer drain publish failed");
            // Re-add to buffer? For now, we lose it
            break;
        }

        drained++;

        // Yield to prevent watchdog
        if (drained % 50 == 0) {
            g_mqtt_client.loop();
            yield();
        }
    }

    DEBUG_INFO_PRINTF("MQTT: Drained %d messages", drained);
    return drained > 0;
}

/**
 * @brief Format FullSensorData as compact JSON
 */
static void format_sensor_json(const FullSensorData* data, char* buffer, size_t size) {
    JsonDocument doc;

    doc["ts"] = data->timestamp;
    doc["id"] = DEVICE_ID;

    // Accelerometer
    JsonArray a = doc["a"].to<JsonArray>();
    a.add(data->imu.accel[0]);
    a.add(data->imu.accel[1]);
    a.add(data->imu.accel[2]);

    // Gyroscope
    JsonArray g = doc["g"].to<JsonArray>();
    g.add(data->imu.gyro[0]);
    g.add(data->imu.gyro[1]);
    g.add(data->imu.gyro[2]);

    // Magnetometer
    JsonArray m = doc["m"].to<JsonArray>();
    m.add(data->imu.mag[0]);
    m.add(data->imu.mag[1]);
    m.add(data->imu.mag[2]);

    // Flex sensors
    JsonArray f = doc["f"].to<JsonArray>();
    for (int i = 0; i < 5; i++) {
        f.add(data->flex.percent[i]);
    }

    // Orientation
    JsonArray o = doc["o"].to<JsonArray>();
    o.add(data->orientation.roll);
    o.add(data->orientation.pitch);
    o.add(data->orientation.yaw);

    serializeJson(doc, buffer, size);
}

/**
 * @brief Format BufferedMessage as compact JSON
 */
static void format_buffered_json(const BufferedMessage* msg, char* buffer, size_t size) {
    JsonDocument doc;

    doc["ts"] = msg->timestamp;
    doc["id"] = DEVICE_ID;

    // Accelerometer
    JsonArray a = doc["a"].to<JsonArray>();
    a.add(msg->accel[0]);
    a.add(msg->accel[1]);
    a.add(msg->accel[2]);

    // Gyroscope
    JsonArray g = doc["g"].to<JsonArray>();
    g.add(msg->gyro[0]);
    g.add(msg->gyro[1]);
    g.add(msg->gyro[2]);

    // Magnetometer
    JsonArray m = doc["m"].to<JsonArray>();
    m.add(msg->mag[0]);
    m.add(msg->mag[1]);
    m.add(msg->mag[2]);

    // Flex sensors
    JsonArray f = doc["f"].to<JsonArray>();
    for (int i = 0; i < 5; i++) {
        f.add(msg->flex[i]);
    }

    // Orientation
    JsonArray o = doc["o"].to<JsonArray>();
    o.add(msg->orientation[0]);
    o.add(msg->orientation[1]);
    o.add(msg->orientation[2]);

    serializeJson(doc, buffer, size);
}
