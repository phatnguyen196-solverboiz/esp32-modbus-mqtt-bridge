#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Implemented by the ESP32 UART/clock adapter, or by the host test fixture.
bool poll_register(int *value);
void meter_retry_delay(void);
int64_t meter_now_ms(void);

// Initialize last_good to -1 before the first poll.
void next_reading(int64_t *last_good, char *payload, size_t capacity);
