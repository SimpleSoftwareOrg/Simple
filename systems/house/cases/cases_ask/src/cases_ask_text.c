#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum {
    MICROS = 1000000,
    DAY_SECONDS = 86400,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    TENS = 10,
    CLOCK_BYTES = 6,
    DAY_ROOM = 16,
    YEAR_CASES = 1000,
    SERIAL_BYTES = 3
};

static const char digits[] = "0123456789";
static const char *const status_words[] = {"unknown", "open", "investigating", "decided", "closed"};
static const char *const place_words[] = {"unknown", "inside", "outside"};
static const char *const level_words[] = {"no access", "view", "contribute"};

void cases_ask_put_plain(rows *builder, core_str_t text) {
    rows_text_masked(builder, CASES_ASK_KEY_TEXT, text, ROWS_MASK_SPACE);
}

void cases_ask_fill_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_text(builder, CASES_ASK_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void cases_ask_put_name(rows *builder, const house_roles_book *roles, uint32_t person) {
    core_str_t name = house_roles_name(roles, person);
    if (name.len > 0u) {
        cases_ask_put_plain(builder, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, person);
}

static void two_digits(char *out, uint32_t value) {
    out[0] = digits[(value / TENS) % TENS];
    out[1] = digits[value % TENS];
}

void cases_ask_put_day(rows *builder, int32_t day) {
    char text[DAY_ROOM] = {0};
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, CASES_ASK_KEY_TEXT, (core_str_t){text, bytes});
}

void cases_ask_put_time(rows *builder, int64_t time_us) {
    int64_t utc = time_us / MICROS;
    int64_t local = utc + eutime_offset_s(utc, CASES_ASK_UTC_OFFSET_S);
    int64_t within = ((local % DAY_SECONDS) + DAY_SECONDS) % DAY_SECONDS;
    uint32_t second = within & UINT32_MAX;
    char clock[CLOCK_BYTES] = {0};
    cases_ask_put_day(builder, eutime_local_day(utc, CASES_ASK_UTC_OFFSET_S));
    two_digits(clock, second / HOUR_SECONDS);
    clock[2] = ':';
    two_digits(clock + 3, (second % HOUR_SECONDS) / MINUTE_SECONDS);
    rows_literal(builder, " ");
    rows_text(builder, CASES_ASK_KEY_TEXT, (core_str_t){clock, CLOCK_BYTES - 1u});
}

void cases_ask_put_number(rows *builder, uint32_t number) {
    char serial[SERIAL_BYTES] = {0};
    uint32_t place = number % YEAR_CASES;
    serial[0] = digits[place / (TENS * TENS)];
    serial[1] = digits[(place / TENS) % TENS];
    serial[2] = digits[place % TENS];
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, number / YEAR_CASES);
    rows_literal(builder, "-");
    rows_text(builder, CASES_ASK_KEY_TEXT, (core_str_t){serial, SERIAL_BYTES});
}

void cases_ask_put_case(rows *builder, const cases_keep_case *found, bool owner) {
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, found->case_id);
    if (!owner) return;
    rows_literal(builder, " (");
    cases_ask_put_number(builder, found->number);
    rows_literal(builder, ")");
}

void cases_ask_put_status(rows *builder, uint8_t status) {
    rows_literal(builder, status_words[status <= CASES_STATUS_CLOSED ? status : 0u]);
}

void cases_ask_put_place(rows *builder, uint8_t place) {
    rows_literal(builder, place_words[place <= CASES_PLACE_OUTSIDE ? place : 0u]);
}

void cases_ask_put_level(rows *builder, uint8_t level) {
    rows_literal(builder, level_words[level <= CASES_LEVEL_CONTRIBUTE ? level : 0u]);
}

int32_t cases_ask_today(int64_t time_us) {
    return eutime_local_day(time_us / MICROS, CASES_ASK_UTC_OFFSET_S);
}

static uint32_t digit_value(char glyph) {
    for (uint32_t value = 0; value < TENS; value++) {
        if (digits[value] == glyph) return value;
    }
    return TENS;
}

uint32_t cases_ask_year(int32_t day) {
    char text[DAY_ROOM] = {0};
    uint32_t year = 0;
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    if (bytes < 4u) return 0;
    for (uint32_t place = 0; place < 4u; place++) {
        uint32_t value = digit_value(text[place]);
        if (value == TENS) return 0;
        year = year * TENS + value;
    }
    return year;
}
