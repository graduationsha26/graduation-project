/**
 * @file message_buffer.h
 * @brief Circular buffer for offline sensor data storage
 *
 * Provides a fixed-size circular buffer to store sensor data during network
 * outages. Supports 500 samples (~30KB RAM) with O(1) insert and remove.
 */

#ifndef MESSAGE_BUFFER_H
#define MESSAGE_BUFFER_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"

// ============================================================================
// Configuration
// ============================================================================

#ifndef OFFLINE_BUFFER_CAPACITY
#define OFFLINE_BUFFER_CAPACITY 500
#endif

// ============================================================================
// Data Structures
// ============================================================================

/**
 * @brief Compact sensor data for buffering
 *
 * Stores essential sensor data in a memory-efficient format.
 * Total size: ~61 bytes per sample
 */
struct BufferedMessage {
    uint64_t timestamp;      ///< Capture time in milliseconds
    float accel[3];          ///< Accelerometer X,Y,Z in g
    float gyro[3];           ///< Gyroscope X,Y,Z in deg/s
    float mag[3];            ///< Magnetometer X,Y,Z in µT
    uint8_t flex[5];         ///< Flex sensor percentages 0-100
    float orientation[3];    ///< Roll, pitch, yaw in degrees
};

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize the message buffer
 *
 * Resets all buffer state to empty. Must be called before use.
 */
void buffer_init();

/**
 * @brief Add a message to the buffer
 *
 * If buffer is full, overwrites the oldest message (circular behavior).
 *
 * @param msg Pointer to message to add
 * @return true if added successfully
 */
bool buffer_add(const BufferedMessage* msg);

/**
 * @brief Remove and return the oldest message
 *
 * @param msg Pointer to store the removed message
 * @return true if message was available, false if buffer empty
 */
bool buffer_remove(BufferedMessage* msg);

/**
 * @brief Peek at the oldest message without removing
 *
 * @param msg Pointer to store the message
 * @return true if message was available, false if buffer empty
 */
bool buffer_peek(BufferedMessage* msg);

/**
 * @brief Get number of messages in buffer
 *
 * @return Number of buffered messages (0 to OFFLINE_BUFFER_CAPACITY)
 */
uint16_t buffer_count();

/**
 * @brief Check if buffer is full
 *
 * @return true if buffer is at capacity
 */
bool buffer_is_full();

/**
 * @brief Check if buffer is empty
 *
 * @return true if buffer has no messages
 */
bool buffer_is_empty();

/**
 * @brief Clear all messages from buffer
 */
void buffer_clear();

/**
 * @brief Get buffer capacity
 *
 * @return Maximum number of messages the buffer can hold
 */
uint16_t buffer_capacity();

/**
 * @brief Get buffer memory usage in bytes
 *
 * @return Approximate RAM usage of the buffer
 */
uint32_t buffer_memory_usage();

#endif // MESSAGE_BUFFER_H
