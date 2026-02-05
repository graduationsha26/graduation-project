/**
 * @file cmg_motor.cpp
 * @brief CMG brushless motor control implementation
 *
 * Implements ESC control using ESP32 LEDC peripheral for 50Hz PWM.
 * Provides soft start/stop ramping for smooth motor control.
 */

#include "cmg_motor.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>

// ============================================================================
// Constants
// ============================================================================

// LEDC configuration
static const uint8_t LEDC_CHANNEL = 2;      // Use channel 2 (0-1 may be used by others)
static const uint8_t LEDC_RESOLUTION = 16;  // 16-bit resolution (0-65535)
static const uint32_t LEDC_FREQ = ESC_FREQ_HZ;

// PWM calculation: duty = (pulse_us * 65536) / (1000000 / freq)
// For 50Hz: period = 20000µs, so duty = (pulse_us * 65536) / 20000
static const uint32_t PWM_PERIOD_US = 1000000 / ESC_FREQ_HZ;  // 20000µs for 50Hz

// ============================================================================
// Static Variables
// ============================================================================

static CMGMotorState g_state;
static uint32_t g_last_update = 0;

// ============================================================================
// Internal Functions
// ============================================================================

/**
 * @brief Convert pulse width (µs) to LEDC duty cycle
 */
static uint32_t pulse_to_duty(uint16_t pulse_us) {
    // Clamp pulse width
    if (pulse_us < ESC_MIN_US) pulse_us = ESC_MIN_US;
    if (pulse_us > ESC_MAX_US) pulse_us = ESC_MAX_US;

    // Calculate duty: (pulse_us * 65536) / period_us
    return (uint32_t)pulse_us * 65536 / PWM_PERIOD_US;
}

/**
 * @brief Set PWM output directly
 */
static void set_pwm(uint16_t pulse_us) {
    uint32_t duty = pulse_to_duty(pulse_us);
    ledcWrite(LEDC_CHANNEL, duty);
    g_state.current_us = pulse_us;
}

/**
 * @brief Calculate interpolated pulse during ramp
 */
static uint16_t calculate_ramp_pulse() {
    uint32_t elapsed = millis() - g_state.ramp_start;
    uint32_t ramp_time = ESC_RAMP_TIME_MS;

    if (elapsed >= ramp_time) {
        return g_state.ramp_to_us;
    }

    // Linear interpolation
    int32_t range = (int32_t)g_state.ramp_to_us - (int32_t)g_state.ramp_from_us;
    int32_t delta = (range * (int32_t)elapsed) / (int32_t)ramp_time;

    return (uint16_t)((int32_t)g_state.ramp_from_us + delta);
}

// ============================================================================
// Public Functions - Initialization
// ============================================================================

bool motor_init() {
    // Initialize state
    g_state.state = MOTOR_STOPPED;
    g_state.enabled = false;
    g_state.target_us = ESC_MIN_US;
    g_state.current_us = ESC_MIN_US;
    g_state.ramp_start = 0;
    g_state.ramp_from_us = ESC_MIN_US;
    g_state.ramp_to_us = ESC_MIN_US;

    // Configure LEDC
    ledcSetup(LEDC_CHANNEL, LEDC_FREQ, LEDC_RESOLUTION);
    ledcAttachPin(ESC_PIN, LEDC_CHANNEL);

    // Set initial pulse (motor off)
    set_pwm(ESC_MIN_US);

    DEBUG_INFO_PRINT("CMG motor initialized");
    DEBUG_INFO_PRINTF("  ESC pin: GPIO%d", ESC_PIN);
    DEBUG_INFO_PRINTF("  PWM: %d Hz, %d-bit resolution", ESC_FREQ_HZ, LEDC_RESOLUTION);
    DEBUG_INFO_PRINTF("  Pulse range: %d-%d µs", ESC_MIN_US, ESC_MAX_US);
    DEBUG_INFO_PRINTF("  Ramp time: %d ms", ESC_RAMP_TIME_MS);

    return true;
}

// ============================================================================
// Public Functions - Control
// ============================================================================

void motor_start() {
    if (g_state.state == MOTOR_RUNNING || g_state.state == MOTOR_RAMPING_UP) {
        return;  // Already running or starting
    }

    DEBUG_INFO_PRINTF("Motor start: ramping to %d µs", g_state.target_us);

    g_state.enabled = true;
    g_state.state = MOTOR_RAMPING_UP;
    g_state.ramp_start = millis();
    g_state.ramp_from_us = g_state.current_us;
    g_state.ramp_to_us = g_state.target_us;
}

void motor_stop() {
    if (g_state.state == MOTOR_STOPPED || g_state.state == MOTOR_RAMPING_DOWN) {
        return;  // Already stopped or stopping
    }

    DEBUG_INFO_PRINT("Motor stop: ramping down");

    g_state.enabled = false;
    g_state.state = MOTOR_RAMPING_DOWN;
    g_state.ramp_start = millis();
    g_state.ramp_from_us = g_state.current_us;
    g_state.ramp_to_us = ESC_MIN_US;
}

void motor_set_speed(uint16_t pulse_us) {
    // Clamp to valid range
    if (pulse_us < ESC_MIN_US) pulse_us = ESC_MIN_US;
    if (pulse_us > ESC_MAX_US) pulse_us = ESC_MAX_US;

    g_state.target_us = pulse_us;

    // If running, initiate ramp to new speed
    if (g_state.state == MOTOR_RUNNING) {
        DEBUG_INFO_PRINTF("Motor speed change: ramping to %d µs", pulse_us);
        g_state.state = MOTOR_RAMPING_UP;  // Use ramp-up for speed changes
        g_state.ramp_start = millis();
        g_state.ramp_from_us = g_state.current_us;
        g_state.ramp_to_us = pulse_us;
    }
}

void motor_set_speed_percent(uint8_t percent) {
    if (percent > 100) percent = 100;

    uint16_t range = ESC_MAX_US - ESC_MIN_US;
    uint16_t pulse_us = ESC_MIN_US + (range * percent / 100);

    motor_set_speed(pulse_us);
}

void motor_emergency_stop() {
    DEBUG_WARN_PRINT("Motor EMERGENCY STOP");

    g_state.enabled = false;
    g_state.state = MOTOR_STOPPED;
    g_state.target_us = ESC_MIN_US;

    // Immediate stop - no ramping
    set_pwm(ESC_MIN_US);
}

// ============================================================================
// Public Functions - Status
// ============================================================================

void motor_update() {
    uint32_t now = millis();

    // Rate limit updates
    if (now - g_last_update < ESC_RAMP_STEP_MS) {
        return;
    }
    g_last_update = now;

    switch (g_state.state) {
        case MOTOR_RAMPING_UP:
        case MOTOR_RAMPING_DOWN: {
            uint16_t pulse = calculate_ramp_pulse();
            set_pwm(pulse);

            // Check if ramp complete
            if (pulse == g_state.ramp_to_us) {
                if (g_state.state == MOTOR_RAMPING_UP) {
                    g_state.state = MOTOR_RUNNING;
                    DEBUG_INFO_PRINT("Motor: ramp up complete");
                } else {
                    g_state.state = MOTOR_STOPPED;
                    DEBUG_INFO_PRINT("Motor: ramp down complete");
                }
            }
            break;
        }

        case MOTOR_RUNNING:
            // Maintain current speed (nothing to do)
            break;

        case MOTOR_STOPPED:
            // Ensure motor stays off
            if (g_state.current_us != ESC_MIN_US) {
                set_pwm(ESC_MIN_US);
            }
            break;
    }
}

const CMGMotorState* motor_get_state() {
    return &g_state;
}

bool motor_is_running() {
    return g_state.state == MOTOR_RUNNING || g_state.state == MOTOR_RAMPING_UP;
}

bool motor_is_ramping() {
    return g_state.state == MOTOR_RAMPING_UP || g_state.state == MOTOR_RAMPING_DOWN;
}

uint8_t motor_get_speed_percent() {
    uint16_t range = ESC_MAX_US - ESC_MIN_US;
    if (range == 0) return 0;

    uint16_t offset = g_state.current_us - ESC_MIN_US;
    return (uint8_t)(offset * 100 / range);
}
