#include "tools/hwmeter/hwname.h"

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"

enum { HWNAME_SECOND_MS = 1000, HWNAME_SECONDS_A_DAY = 86400, HWNAME_HOURS = 24, HWNAME_SIXTY = 60, HWNAME_HUNDRED = 100, HWNAME_TEN = 10 };
enum { HWNAME_DATE_AT = 5, HWNAME_CLOCK_AT = 14, HWNAME_CLOCK_BYTES = 9, HWNAME_YEAR_BYTES = 4, HWNAME_MONTH_BYTES = 2 };

static const char *const hwname_prefixes[HWNAME_KINDS] = {[HWNAME_SECONDS] = "hw1s-", [HWNAME_MINUTES] = "hw1m-"};
static const char hwname_ending[] = ".csv";
static const int64_t hwname_day_ms = (int64_t)HWNAME_SECONDS_A_DAY * HWNAME_SECOND_MS;

core_str_t hwname_prefix(hwname_kind kind) {
    return core_str_from_cstr(kind < HWNAME_KINDS ? hwname_prefixes[kind] : "");
}

static void hwname_put_digits(core_buf_t *into, int64_t number, int64_t first) {
    for (int64_t place = first; place > 0; place /= HWNAME_TEN) {
        core_buf_put_char(into, (char)('0' + number / place % HWNAME_TEN));
    }
}

bool hwname_write(core_buf_t *into, hwname_kind kind, int64_t at_ms) {
    char day[EUTIME_DAY_TEXT_BYTES];
    int64_t seconds = at_ms / HWNAME_SECOND_MS;
    if (kind >= HWNAME_KINDS || at_ms < 0 || at_ms / hwname_day_ms > INT32_MAX
        || eutime_day_to_text((int32_t)(at_ms / hwname_day_ms), day, sizeof day) != sizeof day) {
        return false;
    }
    core_buf_put_str(into, hwname_prefix(kind));
    core_buf_put(into, day, HWNAME_YEAR_BYTES);
    core_buf_put(into, day + HWNAME_YEAR_BYTES + 1, HWNAME_MONTH_BYTES);
    core_buf_put(into, day + sizeof day - HWNAME_MONTH_BYTES, HWNAME_MONTH_BYTES);
    core_buf_put_char(into, 'T');
    hwname_put_digits(into, seconds / HWNAME_SIXTY / HWNAME_SIXTY % HWNAME_HOURS, HWNAME_TEN);
    hwname_put_digits(into, seconds / HWNAME_SIXTY % HWNAME_SIXTY, HWNAME_TEN);
    hwname_put_digits(into, seconds % HWNAME_SIXTY, HWNAME_TEN);
    hwname_put_digits(into, at_ms % HWNAME_SECOND_MS, HWNAME_HUNDRED);
    core_buf_put_str(into, core_str_from_cstr(hwname_ending));
    return !core_buf_overflow(into);
}

static int64_t hwname_of_day_ms(int64_t clock) {
    int64_t seconds = clock / HWNAME_SECOND_MS;
    int64_t minutes = seconds / HWNAME_HUNDRED;
    int64_t hours = minutes / HWNAME_HUNDRED;
    seconds = (hours * HWNAME_SIXTY + minutes % HWNAME_HUNDRED) * HWNAME_SIXTY + seconds % HWNAME_HUNDRED;
    return seconds * HWNAME_SECOND_MS + clock % HWNAME_SECOND_MS;
}

static bool hwname_read_day(const char *date, int32_t *day) {
    char text[EUTIME_DAY_TEXT_BYTES + 1];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    core_buf_put(&into, date, HWNAME_YEAR_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, date + HWNAME_YEAR_BYTES, HWNAME_MONTH_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, date + HWNAME_YEAR_BYTES + HWNAME_MONTH_BYTES, HWNAME_MONTH_BYTES);
    return eutime_day_from_text(core_buf_str(&into), day);
}

bool hwname_read(core_str_t name, hwname_kind kind, int64_t *at_ms) {
    char again[HWNAME_LENGTH + 1];
    core_buf_t into;
    int32_t day = 0;
    uint64_t clock = 0;
    int64_t time_ms;
    if (name.len != HWNAME_LENGTH || !hwname_read_day(name.ptr + HWNAME_DATE_AT, &day)
        || !core_parse_u64((core_str_t){name.ptr + HWNAME_CLOCK_AT, HWNAME_CLOCK_BYTES}, &clock)) {
        return false;
    }
    time_ms = day * hwname_day_ms + hwname_of_day_ms((int64_t)clock);
    (void)core_buf_init(&into, again, sizeof again);
    if (!hwname_write(&into, kind, time_ms) || !core_str_eq(name, core_buf_str(&into))) {
        return false;
    }
    *at_ms = time_ms;
    return true;
}
