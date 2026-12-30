#include "tools/lake/straywork/strayday.h"

#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"

enum { STRAYDAY_LAST = 84005, STRAYDAY_TICK_MS = 10, STRAYDAY_MILLE = 1000, STRAYDAY_YEAR_BYTES = 4, STRAYDAY_MONTH_BYTES = 2 };

typedef enum { STRAYDAY_UNTIL = 0, STRAYDAY_WATCHED, STRAYDAY_COUNT, STRAYDAY_STRAY_MS, STRAYDAY_ALL_MS, STRAYDAY_NUMBERS } strayday_number;

static const uint64_t strayday_most = UINT64_C(1) << 53;
static const char *const strayday_words[] = {[STRAYDAY_NOT_WATCHED] = "not watched", [STRAYDAY_CLEAN] = "clean", [STRAYDAY_STRAYS] = "strays"};

int32_t strayday_of(int64_t at_ms) {
    int64_t day = at_ms / STRAYDAY_MS;
    return at_ms >= 0 && day <= STRAYDAY_LAST ? (int32_t)day : -1;
}

strayday strayday_begin(int32_t day) {
    return (strayday){.day = day, .until_ms = (int64_t)day * STRAYDAY_MS};
}

bool strayday_is_gap(int64_t from_ms, int64_t to_ms) {
    return to_ms <= from_ms || to_ms - from_ms > STRAYDAY_GAP_MS;
}

void strayday_watch(strayday *day, int64_t from_ms, int64_t to_ms) {
    int64_t begin_ms = from_ms > day->until_ms ? from_ms : day->until_ms;
    if (!strayday_is_gap(from_ms, to_ms) && to_ms > begin_ms) {
        day->watched_ms += to_ms - begin_ms;
    }
    day->until_ms = to_ms > day->until_ms ? to_ms : day->until_ms;
}

static uint64_t strayday_plus(uint64_t left, uint64_t right) {
    return right <= strayday_most - left ? left + right : strayday_most;
}

void strayday_add(strayday *day, uint64_t strays, uint64_t stray_ticks, uint64_t all_ticks) {
    day->strays = strayday_plus(day->strays, strays);
    day->stray_ticks = strayday_plus(day->stray_ticks, stray_ticks);
    day->all_ticks = strayday_plus(day->all_ticks, all_ticks);
}

strayday_state strayday_judge(const strayday *day) {
    if (day->watched_ms < STRAYDAY_LEAST_MS) {
        return STRAYDAY_NOT_WATCHED;
    }
    return day->strays == 0u ? STRAYDAY_CLEAN : STRAYDAY_STRAYS;
}

static uint64_t strayday_share(const strayday *day) {
    if (day->all_ticks > day->stray_ticks) {
        return day->stray_ticks * STRAYDAY_MILLE / day->all_ticks;
    }
    return day->stray_ticks > 0u ? STRAYDAY_MILLE : 0u;
}

bool strayday_put_date(core_buf_t *into, int32_t day) {
    char text[EUTIME_DAY_TEXT_BYTES];
    if (eutime_day_to_text(day, text, sizeof text) != sizeof text) {
        return false;
    }
    core_buf_put(into, text, STRAYDAY_YEAR_BYTES);
    core_buf_put(into, text + STRAYDAY_YEAR_BYTES + 1, STRAYDAY_MONTH_BYTES);
    core_buf_put(into, text + sizeof text - STRAYDAY_MONTH_BYTES, STRAYDAY_MONTH_BYTES);
    return !core_buf_overflow(into);
}

bool strayday_take_date(core_str_t text, int32_t *day) {
    char dashed[EUTIME_DAY_TEXT_BYTES + 1];
    core_buf_t into;
    if (text.len != STRAYDAY_DATE_BYTES) {
        return false;
    }
    (void)core_buf_init(&into, dashed, sizeof dashed);
    core_buf_put(&into, text.ptr, STRAYDAY_YEAR_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, text.ptr + STRAYDAY_YEAR_BYTES, STRAYDAY_MONTH_BYTES);
    core_buf_put_char(&into, '-');
    core_buf_put(&into, text.ptr + STRAYDAY_YEAR_BYTES + STRAYDAY_MONTH_BYTES, STRAYDAY_MONTH_BYTES);
    return eutime_day_from_text(core_buf_str(&into), day);
}

bool strayday_write(core_buf_t *into, const strayday *day) {
    const uint64_t numbers[] = {(uint64_t)day->until_ms, (uint64_t)day->watched_ms, day->strays, day->stray_ticks * STRAYDAY_TICK_MS,
                                day->all_ticks * STRAYDAY_TICK_MS, strayday_share(day)};
    core_buf_put_str(into, core_str_from_cstr("day,"));
    if (!strayday_put_date(into, day->day)) {
        return false;
    }
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        core_buf_put_char(into, ',');
        core_buf_put_u64(into, numbers[index]);
    }
    core_buf_put_char(into, ',');
    core_buf_put_str(into, core_str_from_cstr(strayday_words[strayday_judge(day)]));
    core_buf_put_char(into, '\n');
    return !core_buf_overflow(into);
}

static bool strayday_numbers(core_str_t rest, uint64_t *numbers) {
    core_str_t field;
    for (uint32_t index = 0; index < STRAYDAY_NUMBERS; index++) {
        (void)core_str_split_once(rest, core_str_from_cstr(","), &field, &rest);
        if (!core_parse_u64(field, &numbers[index]) || numbers[index] > strayday_most * STRAYDAY_TICK_MS) {
            return false;
        }
    }
    return numbers[STRAYDAY_WATCHED] <= STRAYDAY_MS && numbers[STRAYDAY_COUNT] <= strayday_most;
}

static strayday strayday_from(int32_t day, const uint64_t *numbers) {
    return (strayday){
        .day = day,
        .until_ms = (int64_t)numbers[STRAYDAY_UNTIL],
        .watched_ms = (int64_t)numbers[STRAYDAY_WATCHED],
        .strays = numbers[STRAYDAY_COUNT],
        .stray_ticks = numbers[STRAYDAY_STRAY_MS] / STRAYDAY_TICK_MS,
        .all_ticks = numbers[STRAYDAY_ALL_MS] / STRAYDAY_TICK_MS,
    };
}

static bool strayday_same(core_str_t text, const strayday *day) {
    char again[STRAYDAY_LINE_MAX];
    core_buf_t into;
    (void)core_buf_init(&into, again, sizeof again);
    return strayday_write(&into, day) && core_str_eq(text, core_buf_str(&into));
}

bool strayday_read(core_str_t text, strayday *day) {
    uint64_t numbers[STRAYDAY_NUMBERS];
    strayday parsed = {0};
    core_str_t rest;
    core_str_t date;
    if (!core_str_starts_with(text, core_str_from_cstr("day,")) || !core_str_split_once(text, core_str_from_cstr(","), NULL, &rest)
        || !core_str_split_once(rest, core_str_from_cstr(","), &date, &rest) || !strayday_take_date(date, &parsed.day)
        || !strayday_numbers(rest, numbers)) {
        return false;
    }
    parsed = strayday_from(parsed.day, numbers);
    if (!strayday_same(text, &parsed) || strayday_of(parsed.until_ms) != parsed.day) {
        return false;
    }
    *day = parsed;
    return true;
}
