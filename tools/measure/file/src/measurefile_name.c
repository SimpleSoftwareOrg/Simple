#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/measure/file/measurefile.h"

enum { NAME_DATE_AT = 2, NAME_CLOCK_AT = 11, NAME_START_AT = 18, NAME_ENDING_BYTES = 4, NAME_LEAST = NAME_START_AT + 1 + NAME_ENDING_BYTES };
enum { NAME_YEAR_BYTES = 4, NAME_PAIR_BYTES = 2, NAME_CLOCK_BYTES = 6, NAME_MONTH_AT = 5, NAME_DAY_AT = 8 };
enum { NAME_SIXTY = 60, NAME_HOURS = 24, NAME_HUNDRED = 100, NAME_TEN = 10, NAME_SECOND_MS = 1000, NAME_DAY_MS = 86400000 };

static void put_pair(core_buf_t *into, int64_t number) {
    core_buf_put_char(into, (char)('0' + number / NAME_TEN));
    core_buf_put_char(into, (char)('0' + number % NAME_TEN));
}

bool measurefile_name_write(core_buf_t *into, int64_t at_ms, uint32_t start) {
    char day[EUTIME_DAY_TEXT_BYTES];
    int64_t seconds = at_ms / NAME_SECOND_MS;
    if (at_ms < 0 || start == 0u || at_ms / NAME_DAY_MS > INT32_MAX) return false;
    if (eutime_day_to_text((int32_t)(at_ms / NAME_DAY_MS), day, sizeof day) != sizeof day) return false;
    core_buf_put_str(into, core_str_from_cstr("m-"));
    core_buf_put(into, day, NAME_YEAR_BYTES);
    core_buf_put(into, day + NAME_MONTH_AT, NAME_PAIR_BYTES);
    core_buf_put(into, day + NAME_DAY_AT, NAME_PAIR_BYTES);
    core_buf_put_char(into, 'T');
    put_pair(into, seconds / NAME_SIXTY / NAME_SIXTY % NAME_HOURS);
    put_pair(into, seconds / NAME_SIXTY % NAME_SIXTY);
    put_pair(into, seconds % NAME_SIXTY);
    core_buf_put_char(into, '-');
    core_buf_put_u64(into, start);
    core_buf_put_str(into, core_str_from_cstr(".raw"));
    return !core_buf_overflow(into);
}

static bool read_day(const char *date, int64_t *day_ms) {
    char text[EUTIME_DAY_TEXT_BYTES + 1];
    core_buf_t into;
    int32_t day = 0;
    (void)core_buf_init(&into, text, sizeof text);
    core_buf_put(&into, date, NAME_YEAR_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, date + NAME_YEAR_BYTES, NAME_PAIR_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, date + NAME_YEAR_BYTES + NAME_PAIR_BYTES, NAME_PAIR_BYTES);
    if (!eutime_day_from_text(core_buf_str(&into), &day)) return false;
    *day_ms = (int64_t)day * NAME_DAY_MS;
    return true;
}

static int64_t clock_ms(uint64_t clock) {
    int64_t seconds = (int64_t)(clock % NAME_HUNDRED);
    int64_t minutes = (int64_t)(clock / NAME_HUNDRED % NAME_HUNDRED);
    int64_t hours = (int64_t)(clock / NAME_HUNDRED / NAME_HUNDRED);
    return ((hours * NAME_SIXTY + minutes) * NAME_SIXTY + seconds) * NAME_SECOND_MS;
}

static bool is_written_so(core_str_t name, int64_t at_ms, uint32_t start) {
    char again[MEASUREFILE_NAME_MOST + 1];
    core_buf_t into;
    (void)core_buf_init(&into, again, sizeof again);
    return measurefile_name_write(&into, at_ms, start) && core_str_eq(name, core_buf_str(&into));
}

bool measurefile_name_read(core_str_t name, int64_t *at_ms, uint32_t *start) {
    int64_t day_ms = 0;
    uint64_t clock = 0;
    uint64_t number = 0;
    if (name.len < NAME_LEAST || name.len > MEASUREFILE_NAME_MOST || !read_day(name.ptr + NAME_DATE_AT, &day_ms)) return false;
    if (!core_parse_u64((core_str_t){name.ptr + NAME_CLOCK_AT, NAME_CLOCK_BYTES}, &clock)) return false;
    if (!core_parse_u64((core_str_t){name.ptr + NAME_START_AT, name.len - NAME_START_AT - NAME_ENDING_BYTES}, &number)) return false;
    if (number > UINT32_MAX || !is_written_so(name, day_ms + clock_ms(clock), (uint32_t)number)) return false;
    *at_ms = day_ms + clock_ms(clock);
    *start = (uint32_t)number;
    return true;
}
