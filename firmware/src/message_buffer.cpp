/**
 * @file message_buffer.cpp
 * @brief Circular buffer implementation for offline sensor storage
 *
 * Implements a fixed-size circular buffer for storing sensor data during
 * network outages. Uses O(1) operations for insert and remove.
 */

#include "message_buffer.h"
#include <string.h>

// ============================================================================
// Buffer State
// ============================================================================

static BufferedMessage g_buffer[OFFLINE_BUFFER_CAPACITY];
static uint16_t g_head = 0;      // Next write position
static uint16_t g_tail = 0;      // Next read position
static uint16_t g_count = 0;     // Number of items in buffer

// ============================================================================
// Public Functions
// ============================================================================

void buffer_init() {
    g_head = 0;
    g_tail = 0;
    g_count = 0;
    // Note: We don't need to clear the buffer array itself
}

bool buffer_add(const BufferedMessage* msg) {
    if (!msg) {
        return false;
    }

    // Copy message to buffer at head position
    memcpy(&g_buffer[g_head], msg, sizeof(BufferedMessage));

    // Advance head with wrap-around
    g_head = (g_head + 1) % OFFLINE_BUFFER_CAPACITY;

    // If buffer was full, advance tail (overwrite oldest)
    if (g_count >= OFFLINE_BUFFER_CAPACITY) {
        g_tail = (g_tail + 1) % OFFLINE_BUFFER_CAPACITY;
    } else {
        g_count++;
    }

    return true;
}

bool buffer_remove(BufferedMessage* msg) {
    if (g_count == 0) {
        return false;
    }

    if (msg) {
        memcpy(msg, &g_buffer[g_tail], sizeof(BufferedMessage));
    }

    // Advance tail with wrap-around
    g_tail = (g_tail + 1) % OFFLINE_BUFFER_CAPACITY;
    g_count--;

    return true;
}

bool buffer_peek(BufferedMessage* msg) {
    if (g_count == 0 || !msg) {
        return false;
    }

    memcpy(msg, &g_buffer[g_tail], sizeof(BufferedMessage));
    return true;
}

uint16_t buffer_count() {
    return g_count;
}

bool buffer_is_full() {
    return g_count >= OFFLINE_BUFFER_CAPACITY;
}

bool buffer_is_empty() {
    return g_count == 0;
}

void buffer_clear() {
    g_head = 0;
    g_tail = 0;
    g_count = 0;
}

uint16_t buffer_capacity() {
    return OFFLINE_BUFFER_CAPACITY;
}

uint32_t buffer_memory_usage() {
    return sizeof(g_buffer) + sizeof(g_head) + sizeof(g_tail) + sizeof(g_count);
}
