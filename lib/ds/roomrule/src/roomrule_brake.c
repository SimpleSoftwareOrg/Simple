#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/roomrule/roomrule.h"

roomrule_brake roomrule_brake_next(roomrule_brake brake, uint32_t disk_wait_milli, uint64_t now_ms) {
    if (disk_wait_milli >= ROOMRULE_DISK_LOW_MILLI) {
        bool high = disk_wait_milli > ROOMRULE_DISK_HIGH_MILLI && disk_wait_milli != DEMAND_UNKNOWN;
        return (roomrule_brake){.closed = brake.closed || high};
    }
    if (!brake.low || now_ms < brake.low_since_ms) brake.low_since_ms = now_ms;
    brake.low = true;
    if (now_ms - brake.low_since_ms >= ROOMRULE_DISK_LOW_MS) brake.closed = false;
    return brake;
}
