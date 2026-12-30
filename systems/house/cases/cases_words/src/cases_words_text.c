#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum {
    DAY_ROOM = 16,
    YEAR_CASES = 1000,
    SERIAL_BYTES = 3
};

static const char digits[] = "0123456789";
static const char *const status_words[CASES_WORDS_STATUSES] = {"unknown", "open", "investigating", "decided", "closed"};
static const char *const place_words[CASES_WORDS_PLACES] = {"unknown", "inside", "outside"};
static const char *const level_words[CASES_WORDS_LEVELS] = {"no access", "view", "contribute"};

void cases_words_put_plain(rows *builder, core_str_t text) {
    rows_text_masked(builder, CASES_WORDS_KEY_TEXT, text, ROWS_MASK_SPACE);
}

void cases_words_fill_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_text(builder, CASES_WORDS_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void cases_words_put_name(rows *builder, const house_roles_book *roles, uint32_t person) {
    core_str_t name = house_roles_name(roles, person);
    if (name.len > 0u) {
        cases_words_put_plain(builder, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, person);
}

void cases_words_put_day(rows *builder, int32_t day) {
    char text[DAY_ROOM] = {0};
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, CASES_WORDS_KEY_TEXT, (core_str_t){text, bytes});
}

void cases_words_put_time(rows *builder, int64_t time_us) {
    int64_t utc = time_us / CORE_MICROS_PER_SECOND;
    int64_t local = utc + eutime_offset_s(utc, CASES_WORDS_UTC_OFFSET_S);
    int64_t within = ((local % CORE_SECONDS_PER_DAY) + CORE_SECONDS_PER_DAY) % CORE_SECONDS_PER_DAY;
    char clock[EUTIME_CLOCK_TEXT_BYTES];
    if (eutime_clock_to_text(core_clamp_i32(within), clock, sizeof clock) == 0u) return;
    cases_words_put_day(builder, eutime_local_day(utc, CASES_WORDS_UTC_OFFSET_S));
    rows_literal(builder, " ");
    rows_text(builder, CASES_WORDS_KEY_TEXT, (core_str_t){clock, EUTIME_HOUR_MINUTE_TEXT_BYTES});
}

void cases_words_put_number(rows *builder, uint32_t number) {
    char serial[SERIAL_BYTES] = {0};
    uint32_t rest = number % YEAR_CASES;
    for (uint32_t left = SERIAL_BYTES; left > 0u; left--) {
        serial[left - 1u] = digits[rest % CORE_DECIMAL_BASE];
        rest /= CORE_DECIMAL_BASE;
    }
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, number / YEAR_CASES);
    rows_literal(builder, "-");
    rows_text(builder, CASES_WORDS_KEY_TEXT, (core_str_t){serial, SERIAL_BYTES});
}

void cases_words_put_status(rows *builder, uint8_t status) {
    rows_literal(builder, status_words[status < CASES_WORDS_STATUSES ? status : 0u]);
}

void cases_words_put_place(rows *builder, uint8_t place) {
    rows_literal(builder, place_words[place < CASES_WORDS_PLACES ? place : 0u]);
}

void cases_words_put_level(rows *builder, uint8_t level) {
    rows_literal(builder, level_words[level < CASES_WORDS_LEVELS ? level : 0u]);
}

int32_t cases_words_today(int64_t time_us) {
    return eutime_local_day(time_us / CORE_MICROS_PER_SECOND, CASES_WORDS_UTC_OFFSET_S);
}

int32_t cases_words_tonight(int64_t time_us) {
    return eutime_night(time_us / CORE_MICROS_PER_SECOND, CASES_WORDS_UTC_OFFSET_S);
}

uint32_t cases_words_year(int32_t day) {
    char text[EUTIME_DAY_TEXT_BYTES];
    if (eutime_day_to_text(day, text, sizeof text) == 0u) return 0;
    return (uint32_t)eutime_date_of_day(day).year;
}
