#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rtu.h"

int main(void)
{
    uint8_t req[8];
    const uint8_t expected[] = {1,3,0,0,0,1,0x84,0x0a};
    rtu_request(req);
    assert(memcmp(req, expected, sizeof(req)) == 0);
    assert(rtu_crc((const uint8_t*)"123456789", 9) == 0x4b37);
    uint8_t frame[] = {1,3,2,0xff,0x9c,0,0}; // -10.0 C
    uint16_t crc = rtu_crc(frame,5);
    frame[5] = crc & 255;
    frame[6] = crc >> 8;
    int t = 0;
    assert(rtu_temperature(frame,7,&t) && t == -100);
    assert(!rtu_temperature(frame,6,&t));
    assert(!rtu_temperature(frame,8,&t));
    frame[5] ^= 1;
    assert(!rtu_temperature(frame,7,&t));
    frame[1] = 0x83;
    assert(!rtu_temperature(frame,5,&t));
    puts("PASS: request encoding, CRC vector, signed reading, length, corrupt/exception replies");
}
