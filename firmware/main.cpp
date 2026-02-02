/*
 * Main entry point for the ESP32 firmware.
 * Initializes sensors, WiFi, and MQTT connection.
 */
#include <Arduino.h>
#include "config.h"
#include "imu.h"
#include "mqtt.h"

void setup() {
    Serial.begin(115200);
    // Initialize WiFi
    // Initialize MQTT
    // Initialize IMU
}

void loop() {
    // Read sensor data
    // Publish to MQTT
    delay(100);
}
