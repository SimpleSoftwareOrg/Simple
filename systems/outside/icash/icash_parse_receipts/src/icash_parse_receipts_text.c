#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

int32_t icash_parse_receipts_clamp(int64_t value) {
    return core_clamp_i32(value);
}

bool icash_parse_receipts_local_utc(core_str_t text, int64_t *utc) {
    int32_t day, second;
    if (text.ptr == NULL || text.len != EUTIME_STAMP_TEXT_BYTES || text.ptr[EUTIME_DAY_TEXT_BYTES] != ' ') return false;
    if (!eutime_day_second_read(text, &day, &second)) return false;
    *utc = eutime_local_to_utc(day, second, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
    return true;
}

int32_t icash_parse_receipts_night(int64_t utc) {
    return eutime_night(utc, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
}
