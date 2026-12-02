#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "reading.h"

static bool responses[2];
static unsigned attempts, delays;
static int reading;
static int64_t clock_ms, last_good = -1;

bool poll_register(int *value)
{
    assert(attempts < 2 && delays == attempts);
    if (responses[attempts++]) {
        *value = reading;
        return true;
    }
    return false;
}

void meter_retry_delay(void)
{
    assert(attempts == 1 && delays == 0);
    delays++;
    clock_ms += 50;
}

int64_t meter_now_ms(void)
{
    return clock_ms;
}

static void cycle(int64_t start, bool first, bool retry, const char *expected)
{
    responses[0] = first;
    responses[1] = retry;
    attempts = delays = 0;
    clock_ms = start;
    char json[128];
    next_reading(&last_good, json, sizeof(json));
    assert(attempts == (first ? 1u : 2u));
    assert(delays == attempts - 1);
    if (strcmp(json, expected)) fprintf(stderr, "expected %s\nreceived %s\n", expected, json);
    assert(!strcmp(json, expected));
}

int main(void)
{
    cycle(0, false, false, "{\"quality\":\"stale\",\"temperature_deci_c\":null,\"age_ms\":-1}");
    reading = -100;
    cycle(1000, false, true, "{\"quality\":\"good\",\"temperature_deci_c\":-100,\"age_ms\":0}");
    cycle(2000, false, false, "{\"quality\":\"stale\",\"temperature_deci_c\":null,\"age_ms\":1000}");
    cycle(5000001000LL, false, false, "{\"quality\":\"stale\",\"temperature_deci_c\":null,\"age_ms\":5000000000}");
    reading = 0;
    cycle(5000003000LL, true, false, "{\"quality\":\"good\",\"temperature_deci_c\":0,\"age_ms\":0}");
    assert(last_good == 5000003000LL);
    puts("PASS: first failure, retry success, stale age, 64-bit uptime and recovery");
}
