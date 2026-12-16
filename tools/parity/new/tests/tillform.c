#include "tools/parity/new/tests/tillform.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { UTC_OFFSET = 7200, DAY_S = 86400, HOUR_S = 3600, MINUTE_S = 60, TEN = 10, DATE_BYTES = 10, HOUR_AT = 11, MINUTE_AT = 14, SECOND_AT = 17 };

static void put_two(core_buf_t *out, int64_t value) {
    core_buf_put_u64(out, (uint64_t)(value / TEN));
    core_buf_put_u64(out, (uint64_t)(value % TEN));
}

void tillform_put_time(core_buf_t *out, int64_t utc) {
    char day_text[DATE_BYTES + 1] = {0};
    int32_t day = eutime_local_day(utc, UTC_OFFSET);
    int64_t second = utc + eutime_offset_s(utc, UTC_OFFSET) - (int64_t)day * DAY_S;
    (void)eutime_day_to_text(day, day_text, sizeof day_text);
    core_buf_put_str(out, core_str_from_cstr(day_text));
    core_buf_put_str(out, core_str_from_cstr(" "));
    put_two(out, second / HOUR_S);
    core_buf_put_str(out, core_str_from_cstr(":"));
    put_two(out, second % HOUR_S / MINUTE_S);
    core_buf_put_str(out, core_str_from_cstr(":"));
    put_two(out, second % MINUTE_S);
}

bool tillform_value(core_str_t form, const char *name, char *out, size_t room) {
    core_str_t pair;
    core_str_t key;
    core_str_t value;
    size_t length = 0;
    memset(out, 0, room);
    while (form.len > 0) {
        (void)core_str_split_once(form, core_str_from_cstr("&"), &pair, &form);
        if (!core_str_split_once(pair, core_str_from_cstr("="), &key, &value) || !core_str_eq(key, core_str_from_cstr(name))) continue;
        for (size_t index = 0; index < value.len && length + 1u < room; index++) {
            if (value.ptr[index] != '%' || index + 2u >= value.len) {
                out[length++] = value.ptr[index];
                continue;
            }
            out[length++] = value.ptr[index + 1u] == '2' ? ' ' : ':';
            index += 2u;
        }
        return true;
    }
    return false;
}

uint32_t tillform_number(const char *text) {
    uint32_t value = 0;
    while (*text >= '0' && *text <= '9') value = value * TEN + (uint32_t)(*text++ - '0');
    return value;
}

static bool read_time(const char *text, int32_t *day, int32_t *second) {
    uint32_t hour = tillform_number(text + HOUR_AT);
    uint32_t minute = tillform_number(text + MINUTE_AT);
    *second = (int32_t)(hour * HOUR_S + minute * MINUTE_S + tillform_number(text + SECOND_AT));
    return eutime_day_from_text((core_str_t){text, DATE_BYTES}, day);
}

int64_t tillform_utc(const char *text) {
    int32_t day = 0;
    int32_t second = 0;
    return read_time(text, &day, &second) ? eutime_local_to_utc(day, second, UTC_OFFSET) : 0;
}

int64_t tillform_wall(const char *text) {
    int32_t day = 0;
    int32_t second = 0;
    return read_time(text, &day, &second) ? (int64_t)day * DAY_S + second : 0;
}

int64_t tillform_wall_of(int64_t utc) {
    return utc + eutime_offset_s(utc, UTC_OFFSET);
}
