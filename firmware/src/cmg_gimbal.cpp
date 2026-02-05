/**
 * @file cmg_gimbal.cpp
 * @brief CMG gimbal servo control implementation
 *
 * Implements two-axis gimbal control using ESP32Servo library.
 * Provides software angle limits and rate-limited smooth movement.
 */

#include "cmg_gimbal.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>
#include <ESP32Servo.h>

// ============================================================================
// Constants
// ============================================================================

// Servo pulse width range (standard hobby servos)
static const int SERVO_MIN_US = 500;   // Minimum pulse width
static const int SERVO_MAX_US = 2500;  // Maximum pulse width

// Servo angle range (physical limits)
static const int SERVO_PHYSICAL_MIN = -90;
static const int SERVO_PHYSICAL_MAX = 90;

// ============================================================================
// Static Variables
// ============================================================================

static Servo g_pitch_servo;
static Servo g_yaw_servo;
static GimbalServoState g_state;
static uint32_t g_last_update = 0;
static bool g_initialized = false;

// ============================================================================
// Internal Functions
// ============================================================================

/**
 * @brief Clamp angle to configured limits
 */
static float clamp_angle(float angle) {
    if (angle < g_state.min_angle) return g_state.min_angle;
    if (angle > g_state.max_angle) return g_state.max_angle;
    return angle;
}

/**
 * @brief Convert angle to servo position (0-180 for library)
 *
 * Maps our angle range (e.g., -45 to +45) to servo range (0-180)
 */
static int angle_to_servo(float angle) {
    // Map from physical range to 0-180
    float normalized = (angle - SERVO_PHYSICAL_MIN) / (float)(SERVO_PHYSICAL_MAX - SERVO_PHYSICAL_MIN);
    return (int)(normalized * 180.0f);
}

/**
 * @brief Move toward target with rate limiting
 *
 * @param current Current angle
 * @param target Target angle
 * @return New angle after rate-limited movement
 */
static float move_toward(float current, float target) {
    float diff = target - current;

    // Check if already at target (within tolerance)
    if (fabs(diff) < 0.1f) {
        return target;
    }

    // Rate limit the movement
    if (diff > SERVO_RATE_LIMIT) {
        return current + SERVO_RATE_LIMIT;
    } else if (diff < -SERVO_RATE_LIMIT) {
        return current - SERVO_RATE_LIMIT;
    }

    return target;
}

// ============================================================================
// Public Functions - Initialization
// ============================================================================

bool gimbal_init() {
    // Initialize state
    g_state.current_angle[AXIS_PITCH] = 0.0f;
    g_state.current_angle[AXIS_YAW] = 0.0f;
    g_state.target_angle[AXIS_PITCH] = 0.0f;
    g_state.target_angle[AXIS_YAW] = 0.0f;
    g_state.min_angle = SERVO_MIN_ANGLE;
    g_state.max_angle = SERVO_MAX_ANGLE;
    g_state.moving[AXIS_PITCH] = false;
    g_state.moving[AXIS_YAW] = false;

    // Allow allocation of all timers for servo library
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2);
    ESP32PWM::allocateTimer(3);

    // Configure servos
    g_pitch_servo.setPeriodHertz(50);  // Standard 50Hz servo
    g_yaw_servo.setPeriodHertz(50);

    // Attach servos to pins
    if (!g_pitch_servo.attach(SERVO_PITCH_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        DEBUG_ERROR_PRINT("Gimbal: Failed to attach pitch servo");
        return false;
    }

    if (!g_yaw_servo.attach(SERVO_YAW_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        DEBUG_ERROR_PRINT("Gimbal: Failed to attach yaw servo");
        g_pitch_servo.detach();
        return false;
    }

    // Move to center position
    g_pitch_servo.write(angle_to_servo(0.0f));
    g_yaw_servo.write(angle_to_servo(0.0f));

    g_initialized = true;

    DEBUG_INFO_PRINT("Gimbal servos initialized");
    DEBUG_INFO_PRINTF("  Pitch pin: GPIO%d", SERVO_PITCH_PIN);
    DEBUG_INFO_PRINTF("  Yaw pin: GPIO%d", SERVO_YAW_PIN);
    DEBUG_INFO_PRINTF("  Angle range: %d to %d degrees", SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
    DEBUG_INFO_PRINTF("  Rate limit: %.1f deg/update", SERVO_RATE_LIMIT);

    return true;
}

// ============================================================================
// Public Functions - Control
// ============================================================================

void gimbal_set_pitch(float angle) {
    if (!g_initialized) return;

    angle = clamp_angle(angle);
    g_state.target_angle[AXIS_PITCH] = angle;

    if (fabs(angle - g_state.current_angle[AXIS_PITCH]) > 0.1f) {
        g_state.moving[AXIS_PITCH] = true;
    }
}

void gimbal_set_yaw(float angle) {
    if (!g_initialized) return;

    angle = clamp_angle(angle);
    g_state.target_angle[AXIS_YAW] = angle;

    if (fabs(angle - g_state.current_angle[AXIS_YAW]) > 0.1f) {
        g_state.moving[AXIS_YAW] = true;
    }
}

void gimbal_set_position(float pitch, float yaw) {
    gimbal_set_pitch(pitch);
    gimbal_set_yaw(yaw);
}

void gimbal_center() {
    gimbal_set_position(0.0f, 0.0f);
}

// ============================================================================
// Public Functions - Status
// ============================================================================

void gimbal_update() {
    if (!g_initialized) return;

    uint32_t now = millis();

    // Rate limit updates
    if (now - g_last_update < SERVO_UPDATE_RATE_MS) {
        return;
    }
    g_last_update = now;

    // Update pitch
    if (g_state.moving[AXIS_PITCH]) {
        float new_angle = move_toward(g_state.current_angle[AXIS_PITCH],
                                       g_state.target_angle[AXIS_PITCH]);

        if (new_angle != g_state.current_angle[AXIS_PITCH]) {
            g_state.current_angle[AXIS_PITCH] = new_angle;
            g_pitch_servo.write(angle_to_servo(new_angle));
        }

        // Check if reached target
        if (fabs(new_angle - g_state.target_angle[AXIS_PITCH]) < 0.1f) {
            g_state.moving[AXIS_PITCH] = false;
        }
    }

    // Update yaw
    if (g_state.moving[AXIS_YAW]) {
        float new_angle = move_toward(g_state.current_angle[AXIS_YAW],
                                       g_state.target_angle[AXIS_YAW]);

        if (new_angle != g_state.current_angle[AXIS_YAW]) {
            g_state.current_angle[AXIS_YAW] = new_angle;
            g_yaw_servo.write(angle_to_servo(new_angle));
        }

        // Check if reached target
        if (fabs(new_angle - g_state.target_angle[AXIS_YAW]) < 0.1f) {
            g_state.moving[AXIS_YAW] = false;
        }
    }
}

const GimbalServoState* gimbal_get_state() {
    return &g_state;
}

float gimbal_get_pitch() {
    return g_state.current_angle[AXIS_PITCH];
}

float gimbal_get_yaw() {
    return g_state.current_angle[AXIS_YAW];
}

bool gimbal_is_moving() {
    return g_state.moving[AXIS_PITCH] || g_state.moving[AXIS_YAW];
}

bool gimbal_axis_moving(GimbalAxis axis) {
    if (axis != AXIS_PITCH && axis != AXIS_YAW) return false;
    return g_state.moving[axis];
}
