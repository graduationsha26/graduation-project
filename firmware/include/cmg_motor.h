/**
 * @file cmg_motor.h
 * @brief CMG brushless motor control via ESC
 *
 * Provides control for a brushless motor using an Electronic Speed Controller (ESC).
 * Implements soft start/stop ramping to prevent current spikes and mechanical stress.
 */

#ifndef CMG_MOTOR_H
#define CMG_MOTOR_H

#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Configuration Defaults
// ============================================================================

#ifndef ESC_PIN
#define ESC_PIN 13
#endif

#ifndef ESC_FREQ_HZ
#define ESC_FREQ_HZ 50
#endif

#ifndef ESC_MIN_US
#define ESC_MIN_US 1000
#endif

#ifndef ESC_MAX_US
#define ESC_MAX_US 2000
#endif

#ifndef ESC_RAMP_TIME_MS
#define ESC_RAMP_TIME_MS 3000
#endif

#ifndef ESC_RAMP_STEP_MS
#define ESC_RAMP_STEP_MS 30
#endif

// ============================================================================
// Data Structures
// ============================================================================

/**
 * @brief Motor state enumeration
 */
enum MotorState {
    MOTOR_STOPPED = 0,    ///< Motor off, pulse at ESC_MIN_US
    MOTOR_RAMPING_UP,     ///< Soft start in progress
    MOTOR_RUNNING,        ///< At target speed
    MOTOR_RAMPING_DOWN    ///< Soft stop in progress
};

/**
 * @brief Motor runtime state
 */
struct CMGMotorState {
    MotorState state;        ///< Current motor state
    bool enabled;            ///< Motor enable flag
    uint16_t target_us;      ///< Target pulse width (1000-2000 µs)
    uint16_t current_us;     ///< Current pulse width
    uint32_t ramp_start;     ///< Timestamp when ramp started
    uint16_t ramp_from_us;   ///< Pulse width at ramp start
    uint16_t ramp_to_us;     ///< Target pulse width for ramp
};

// ============================================================================
// Public API - Initialization
// ============================================================================

/**
 * @brief Initialize CMG motor control
 *
 * Configures LEDC peripheral for ESC PWM output.
 *
 * @return true if initialization successful
 */
bool motor_init();

// ============================================================================
// Public API - Control
// ============================================================================

/**
 * @brief Start motor with soft ramp
 *
 * Begins soft start sequence to reach the current target speed.
 * Motor accelerates gradually over ESC_RAMP_TIME_MS.
 */
void motor_start();

/**
 * @brief Stop motor with soft ramp
 *
 * Begins soft stop sequence. Motor decelerates gradually
 * to minimum pulse width over ESC_RAMP_TIME_MS.
 */
void motor_stop();

/**
 * @brief Set target motor speed
 *
 * Sets the target pulse width. If motor is running, it will
 * ramp to the new speed. If stopped, speed takes effect on next start.
 *
 * @param pulse_us Target pulse width (ESC_MIN_US to ESC_MAX_US)
 */
void motor_set_speed(uint16_t pulse_us);

/**
 * @brief Set speed as percentage
 *
 * Convenience function to set speed as 0-100%.
 *
 * @param percent Speed percentage (0 = min, 100 = max)
 */
void motor_set_speed_percent(uint8_t percent);

/**
 * @brief Emergency stop
 *
 * Immediately sets motor to minimum pulse without ramping.
 * Use only in emergency situations.
 */
void motor_emergency_stop();

// ============================================================================
// Public API - Status
// ============================================================================

/**
 * @brief Update motor state (call regularly)
 *
 * Handles ramping calculations and PWM updates.
 * Must be called frequently (every 10-30ms) for smooth ramping.
 */
void motor_update();

/**
 * @brief Get current motor state
 *
 * @return Pointer to CMGMotorState (read-only)
 */
const CMGMotorState* motor_get_state();

/**
 * @brief Check if motor is running
 *
 * @return true if motor is running or ramping up
 */
bool motor_is_running();

/**
 * @brief Check if motor is ramping
 *
 * @return true if soft start/stop in progress
 */
bool motor_is_ramping();

/**
 * @brief Get current speed as percentage
 *
 * @return Speed percentage (0-100)
 */
uint8_t motor_get_speed_percent();

#endif // CMG_MOTOR_H
