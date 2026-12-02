#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uint16_t rtu_crc(const uint8_t *data, size_t len);
void rtu_request(uint8_t frame[8]);
bool rtu_temperature(const uint8_t *frame, size_t len, int *tenths);
