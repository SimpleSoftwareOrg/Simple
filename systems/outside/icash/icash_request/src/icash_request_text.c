#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_request/src/icash_request_part.h"

enum { CLOCK_AT = EUTIME_DAY_TEXT_BYTES + 1 };

size_t icash_request_local_text(int64_t utc, char out[ICASH_REQUEST_LOCAL_TEXT_BYTES]) {
    int32_t day;
    int64_t second;
    if (out == NULL || utc <= 0 || utc >= ICASH_REQUEST_UTC_MAX) return 0;
    day = eutime_local_day(utc, ICASH_REQUEST_UTC_OFFSET_S);
    second = utc + eutime_offset_s(utc, ICASH_REQUEST_UTC_OFFSET_S) - (int64_t)day * CORE_SECONDS_PER_DAY;
    if (second < 0 || second >= CORE_SECONDS_PER_DAY) return 0;
    if (eutime_day_to_text(day, out, ICASH_REQUEST_LOCAL_TEXT_BYTES) != EUTIME_DAY_TEXT_BYTES) return 0;
    out[EUTIME_DAY_TEXT_BYTES] = ' ';
    if (eutime_clock_to_text(core_clamp_i32(second), out + CLOCK_AT, EUTIME_CLOCK_TEXT_BYTES) == 0) return 0;
    return ICASH_REQUEST_LOCAL_TEXT_BYTES;
}
