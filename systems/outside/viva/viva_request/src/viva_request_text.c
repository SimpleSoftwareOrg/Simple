#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_request/src/viva_request_part.h"

enum { CLOCK_AT = EUTIME_DAY_TEXT_BYTES + 1, SIGN_AT = EUTIME_STAMP_TEXT_BYTES, OFFSET_AT = SIGN_AT + 1 };

size_t viva_request_local_text(int64_t utc, char out[VIVA_REQUEST_LOCAL_TEXT_BYTES]) {
    int32_t day;
    int64_t second;
    if (out == NULL || utc <= 0 || utc >= VIVA_REQUEST_UTC_MAX) return 0;
    day = eutime_local_day(utc, VIVA_REQUEST_UTC_OFFSET_S);
    second = utc + eutime_offset_s(utc, VIVA_REQUEST_UTC_OFFSET_S) - (int64_t)day * CORE_SECONDS_PER_DAY;
    if (second < 0 || second >= CORE_SECONDS_PER_DAY) return 0;
    if (eutime_day_to_text(day, out, VIVA_REQUEST_LOCAL_TEXT_BYTES) != EUTIME_DAY_TEXT_BYTES) return 0;
    out[EUTIME_DAY_TEXT_BYTES] = 'T';
    if (eutime_clock_to_text(core_clamp_i32(second), out + CLOCK_AT, EUTIME_CLOCK_TEXT_BYTES) == 0) return 0;
    return VIVA_REQUEST_LOCAL_TEXT_BYTES;
}

size_t viva_request_offset_text(int64_t utc, char out[VIVA_REQUEST_OFFSET_TEXT_BYTES]) {
    char clock[EUTIME_CLOCK_TEXT_BYTES];
    int32_t offset;
    if (out == NULL || viva_request_local_text(utc, out) != VIVA_REQUEST_LOCAL_TEXT_BYTES) return 0;
    offset = eutime_offset_s(utc, VIVA_REQUEST_UTC_OFFSET_S);
    if (eutime_clock_to_text(offset, clock, sizeof clock) == 0) return 0;
    out[SIGN_AT] = '+';
    memcpy(out + OFFSET_AT, clock, EUTIME_HOUR_MINUTE_TEXT_BYTES);
    return VIVA_REQUEST_OFFSET_TEXT_BYTES;
}
