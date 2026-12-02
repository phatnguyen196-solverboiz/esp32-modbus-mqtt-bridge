#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rtu.h"

static void checksum(uint8_t *f)
{
    uint16_t crc = rtu_crc(f, 5);
    f[5] = crc & 255;
    f[6] = crc >> 8;
}

static void rejects(const uint8_t *f, size_t size)
{
    int result = 70000;
    assert(!rtu_temperature(f, size, &result));
    assert(result == 70000);
}

static void test_request(void)
{
    const uint8_t expected[] = {1,3,0,0,0,1,0x84,0x0a};
    uint8_t req[8];
    rtu_request(req);
    assert(memcmp(req, expected, sizeof(req)) == 0);
    assert(rtu_crc((const uint8_t*)"123456789", 9) == 0x4b37);
    assert(rtu_crc(req, sizeof(req)) == 0);
}

static void test_signed_range(void)
{
    uint8_t f[] = {1,3,2,0,0,0,0};
    for (int want = -32768; want <= 32767; want++) {
        uint16_t bits = (uint16_t)want;
        f[3] = bits >> 8;
        f[4] = bits & 255;
        checksum(f);
        int result;
        assert(rtu_temperature(f, sizeof(f), &result) && result == want);
    }
}

static void test_rejection(void)
{
    uint8_t f[] = {1,3,2,0xff,0x9c,0,0,0};
    checksum(f);
    for (size_t n = 0; n < 7; n++) rejects(f,n);
    rejects(f,8);
    for (unsigned bit = 0; bit < 56; bit++) {
        f[bit/8] ^= 1u << (bit%8);
        rejects(f,7);
        f[bit/8] ^= 1u << (bit%8);
    }
    // Recompute CRC so the header validation alone has to reject these.
    for (unsigned field = 0; field < 3; field++) {
        f[field]++;
        checksum(f);
        rejects(f,7);
        f[field]--;
    }
    const uint8_t exception[] = {1,0x83,2,0xc0,0xf1};
    rejects(exception,sizeof(exception));
}

int main(void)
{
    test_request();
    test_signed_range();
    test_rejection();
    puts("PASS: wire vectors, full signed range, single-bit corruption, invalid frames");
}
