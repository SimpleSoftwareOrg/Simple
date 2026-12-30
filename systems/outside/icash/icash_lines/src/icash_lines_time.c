#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

static const char unset_time[] = "0000-00-00 00:00:00";

bool icash_lines_local_utc(core_str_t text, int64_t *utc) {
    int32_t day, second;
    if (text.ptr == NULL || text.len != EUTIME_STAMP_TEXT_BYTES || text.ptr[EUTIME_DAY_TEXT_BYTES] != ' ') return false;
    if (icash_lines_text_is(text, unset_time)) {
        *utc = 0;
        return true;
    }
    if (!eutime_day_second_read(text, &day, &second)) return false;
    *utc = eutime_local_to_utc(day, second, ICASH_LINES_UTC_OFFSET_S);
    return true;
}
