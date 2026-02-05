/**
 * Configuration Template for ESP32 Smart Glove Firmware
 *
 * Copy this file to config.h and fill in your actual credentials.
 * config.h is gitignored to protect sensitive information.
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// Device Identity
// ============================================================================
#define DEVICE_ID "GLOVE-001"           // Unique device identifier
#define FIRMWARE_VERSION "1.0.0"         // Semantic version

// ============================================================================
// Default WiFi Configuration (Optional - WiFiManager will override)
// ============================================================================
// These are fallback values only used if WiFiManager hasn't configured WiFi
#define DEFAULT_WIFI_SSID ""
#define DEFAULT_WIFI_PASS ""

// ============================================================================
// MQTT Broker Configuration
// ============================================================================
#define MQTT_BROKER "192.168.1.100"      // Your backend server IP or hostname
#define MQTT_PORT 1883                    // MQTT broker port
#define MQTT_USER ""                      // MQTT username (empty if no auth)
#define MQTT_PASS ""                      // MQTT password (empty if no auth)
#define MQTT_KEEP_ALIVE_SEC 15           // Keep-alive interval in seconds
#define MQTT_BUFFER_SIZE 256             // Max message size in bytes
#define MQTT_PUBLISH_RATE_HZ 100         // Publishing rate (100Hz = 10ms interval)

// MQTT Topics
#define MQTT_TOPIC_SENSORS "tremo/sensors"
#define MQTT_TOPIC_COMMANDS "tremo/commands"
#define MQTT_TOPIC_STATUS "tremo/status"

// ============================================================================
// Hardware Pin Configuration
// ============================================================================
// I2C pins for MPU9250 IMU
#define IMU_SDA_PIN 21
#define IMU_SCL_PIN 22

// IMU I2C address (AD0 pin state)
#define IMU_ADDR_AD0_LOW  0x68
#define IMU_ADDR_AD0_HIGH 0x69

// Flex sensor ADC pins (ADC1 only - ADC2 conflicts with WiFi)
#define FLEX_PIN_THUMB  36            // ADC1_CH0
#define FLEX_PIN_INDEX  39            // ADC1_CH3
#define FLEX_PIN_MIDDLE 34            // ADC1_CH6
#define FLEX_PIN_RING   35            // ADC1_CH7
#define FLEX_PIN_PINKY  32            // ADC1_CH4

// Status LED pins (RGB LED)
#define LED_RED_PIN 25
#define LED_GREEN_PIN 26
#define LED_BLUE_PIN 27

// ============================================================================
// Sensor Configuration
// ============================================================================
// IMU sensor ranges
#define ACCEL_RANGE_8G    1           // ±8g (recommended for tremor detection)
#define GYRO_RANGE_500DPS 1           // ±500°/s (recommended)

// Sample rates
#define IMU_SAMPLE_RATE_HZ   100      // 100Hz for IMU and sensor fusion
#define FLEX_SAMPLE_RATE_HZ  50       // 50Hz for flex sensors
#define DEFAULT_SAMPLE_RATE_HZ 10     // Legacy: MQTT publishing rate

// I2C configuration
#define I2C_FREQUENCY 400000          // I2C bus frequency (400kHz)

// ============================================================================
// Buffer Configuration
// ============================================================================
#define RAM_BUFFER_SIZE 1000              // Number of samples in RAM buffer
#define SPIFFS_BATCH_SIZE 100             // Readings per SPIFFS file
#define OFFLINE_BUFFER_CAPACITY 500       // Number of sensor samples to buffer offline

// ============================================================================
// CMG Motor Configuration (Brushless motor via ESC)
// ============================================================================
#define ESC_PIN 13                        // ESC signal output (LEDC channel 2)
#define ESC_FREQ_HZ 50                    // ESC PWM frequency (standard 50Hz)
#define ESC_MIN_US 1000                   // Minimum pulse width (motor off)
#define ESC_MAX_US 2000                   // Maximum pulse width (full speed)
#define ESC_RAMP_TIME_MS 3000             // Soft start/stop duration (3 seconds)
#define ESC_RAMP_STEP_MS 30               // Time between ramp increments

// ============================================================================
// Gimbal Servo Configuration
// ============================================================================
#define SERVO_PITCH_PIN 14                // Pitch servo signal (LEDC channel 3)
#define SERVO_YAW_PIN 15                  // Yaw servo signal (LEDC channel 4)
#define SERVO_MIN_ANGLE -45               // Minimum gimbal angle (degrees)
#define SERVO_MAX_ANGLE 45                // Maximum gimbal angle (degrees)
#define SERVO_UPDATE_RATE_MS 20           // Servo update interval (50Hz)
#define SERVO_RATE_LIMIT 5.0f             // Max degrees per update for smooth motion

#endif // CONFIG_H
