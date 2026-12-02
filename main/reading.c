#include <inttypes.h>
#include <stdio.h>
#include "reading.h"

void next_reading(int64_t *last_good, char *payload, size_t capacity)
{
    int value = 0;
    bool ok = poll_register(&value);
    if (!ok) {
        meter_retry_delay();
        ok = poll_register(&value);
    }
    int64_t now = meter_now_ms();
    if (ok) {
        *last_good = now;
        snprintf(payload, capacity,
                 "{\"quality\":\"good\",\"temperature_deci_c\":%d,\"age_ms\":0}", value);
    } else {
        int64_t age = *last_good < 0 ? -1 : now - *last_good;
        snprintf(payload, capacity,
                 "{\"quality\":\"stale\",\"temperature_deci_c\":null,\"age_ms\":%" PRId64 "}", age);
    }
}
