#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/usage/read/usage_read.h"

enum { USAGE_TIME_BYTES = 24, USAGE_TIME_PARTS = 4 };

typedef struct usage_time_part {
    uint8_t place;
    uint8_t digits;
    uint16_t most;
    uint16_t scale;
    char before;
} usage_time_part;

static const usage_time_part usage_time_parts[USAGE_TIME_PARTS] = {
    {11, 2, 23, 24, 'T'},
    {14, 2, 59, 60, ':'},
    {17, 2, 59, 60, ':'},
    {20, 3, 999, 1000, '.'},
};

bool usage_time_read(core_str_t text, int64_t *time_ms) {
    core_str_t day_text = {text.ptr, EUTIME_DAY_TEXT_BYTES};
    int32_t day = 0;
    int64_t total;
    uint32_t index;
    if (text.len != USAGE_TIME_BYTES || text.ptr[text.len - 1] != 'Z') return false;
    if (!eutime_day_from_text(day_text, &day)) return false;
    total = day;
    for (index = 0; index < USAGE_TIME_PARTS; index++) {
        const usage_time_part *part = &usage_time_parts[index];
        core_str_t digits = {text.ptr + part->place, part->digits};
        uint64_t number = 0;
        if (text.ptr[part->place - 1] != part->before) return false;
        if (!core_parse_u64(digits, &number) || number > part->most) return false;
        total = total * part->scale + (int64_t)number;
    }
    *time_ms = total;
    return true;
}
