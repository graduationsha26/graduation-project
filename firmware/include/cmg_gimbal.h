/**
 * @file cmg_gimbal.h
 * @brief CMG gimbal servo control
 *
 * Provides control for two-axis gimbal servos to adjust CMG orientation.
 * Implements software angle limits and smooth movement with rate limiting.
 */

#ifndef CMG_GIMBAL_H
#define CMG_GIMBAL_H

#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Configuration Defaults
// ============================================================================

#ifndef SERVO_PITCH_PIN
#define SERVO_PITCH_PIN 14
#endif

#ifndef SERVO_YAW_PIN
#define SERVO_YAW_PIN 15
#endif

#ifndef SERVO_MIN_ANGLE
#define SERVO_MIN_ANGLE -45
#endif

#ifndef SERVO_MAX_ANGLE
#define SERVO_MAX_ANGLE 45
#endif

#ifndef SERVO_UPDATE_RATE_MS
#define SERVO_UPDATE_RATE_MS 20
#endif

#ifndef SERVO_RATE_LIMIT
#define SERVO_RATE_LIMIT 5.0f  // Max degrees per update
#endif

// ============================================================================
// Data Structures
// ============================================================================

/**
 * @brief Gimbal axis enumeration
 */
enum GimbalAxis {
    AXIS_PITCH = 0,
    AXIS_YAW = 1
};

/**
 * @brief Gimbal runtime state
 */
struct GimbalServoState {
    float current_angle[2];    ///< Current servo angles [pitch, yaw]
    float target_angle[2];     ///< Target servo angles
    float min_angle;           ///< Minimum allowed angle (degrees)
    float max_angle;           ///< Maximum allowed angle (degrees)
    bool moving[2];            ///< Movement in progress flags
};

// ============================================================================
// Public API - Initialization
// ============================================================================

/**
 * @brief Initialize gimbal servo control
 *
 * Configures ESP32Servo library for two servo channels.
 *
 * @return true if initialization successful
 */
bool gimbal_init();

// ============================================================================
// Public API - Control
// ============================================================================

/**
 * @brief Set pitch servo angle
 *
 * Sets target angle for pitch axis. Movement is rate-limited for smoothness.
 *
 * @param angle Target angle in degrees (clamped to min/max)
 */
void gimbal_set_pitch(float angle);

/**
 * @brief Set yaw servo angle
 *
 * Sets target angle for yaw axis. Movement is rate-limited for smoothness.
 *
 * @param angle Target angle in degrees (clamped to min/max)
 */
void gimbal_set_yaw(float angle);

/**
 * @brief Set both servo angles
 *
 * Convenience function to set both axes at once.
 *
 * @param pitch Target pitch angle in degrees
 * @param yaw Target yaw angle in degrees
 */
void gimbal_set_position(float pitch, float yaw);

/**
 * @brief Move to center position
 *
 * Sets both servos to 0 degrees (center).
 */
void gimbal_center();

// ============================================================================
// Public API - Status
// ============================================================================

/**
 * @brief Update gimbal servos (call regularly)
 *
 * Handles smooth movement and rate limiting.
 * Must be called frequently (every 20ms) for smooth motion.
 */
void gimbal_update();

/**
 * @brief Get current gimbal state
 *
 * @return Pointer to GimbalServoState (read-only)
 */
const GimbalServoState* gimbal_get_state();

/**
 * @brief Get current pitch angle
 *
 * @return Current pitch angle in degrees
 */
float gimbal_get_pitch();

/**
 * @brief Get current yaw angle
 *
 * @return Current yaw angle in degrees
 */
float gimbal_get_yaw();

/**
 * @brief Check if gimbal is moving
 *
 * @return true if either axis is moving toward target
 */
bool gimbal_is_moving();

/**
 * @brief Check if specific axis is moving
 *
 * @param axis Axis to check (AXIS_PITCH or AXIS_YAW)
 * @return true if axis is moving toward target
 */
bool gimbal_axis_moving(GimbalAxis axis);

#endif // CMG_GIMBAL_H
