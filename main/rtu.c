#include "rtu.h"
#include <string.h>

uint16_t rtu_crc(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
    }
    return crc;
}

void rtu_request(uint8_t frame[8])
{
    const uint8_t query[] = {1, 3, 0, 0, 0, 1};
    memcpy(frame, query, sizeof(query));
    uint16_t crc = rtu_crc(query, sizeof(query));
    frame[6] = crc & 0xff;
    frame[7] = crc >> 8;
}

bool rtu_temperature(const uint8_t *frame, size_t len, int *tenths)
{
    if (len != 7 || frame[0] != 1 || frame[1] != 3 || frame[2] != 2)
        return false;
    if (rtu_crc(frame, 5) != (uint16_t)(frame[5] | (frame[6] << 8)))
        return false;
    int value = frame[3] * 256 + frame[4];
    *tenths = value >= 32768 ? value - 65536 : value;
    return true;
}
