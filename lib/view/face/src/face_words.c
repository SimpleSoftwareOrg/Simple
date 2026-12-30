#include "lib/view/face/face_words.h"

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"

enum { FACE_CENTS_DECIMALS = 2, FACE_TEN = 10, FACE_GROUP = 3, FACE_DIGITS_MOST = 20, FACE_HOUR_MINUTES = 60, FACE_DAY_S = 86400, FACE_YEAR_BYTES = 4 };

static const char face_digits[] = "0123456789";
static const char face_minus[] = "\xE2\x88\x92";
static const char face_euro_sign[] = "\xC2\xA0\xE2\x82\xAC";

static void face_put_grouped(core_buf_t *out, uint64_t value) {
    char reversed[FACE_DIGITS_MOST];
    uint32_t count = 0;
    uint64_t rest = value;
    do {
        reversed[count] = face_digits[rest % FACE_TEN];
        rest /= FACE_TEN;
        count++;
    } while (rest > 0);
    while (count > 0) {
        count--;
        core_buf_put_char(out, reversed[count]);
        if (count > 0 && count % FACE_GROUP == 0) core_buf_put_char(out, ',');
    }
}

static void face_put_pair(core_buf_t *out, uint64_t value) {
    core_buf_put_char(out, face_digits[value / FACE_TEN % FACE_TEN]);
    core_buf_put_char(out, face_digits[value % FACE_TEN]);
}

static uint64_t face_put_sign(core_buf_t *out, int64_t value) {
    if (value >= 0) return (uint64_t)value;
    core_buf_put_str(out, core_str_from_cstr(face_minus));
    return (uint64_t)0 - (uint64_t)value;
}

static bool face_words_open(face_words *words, core_buf_t *out) {
    return words != NULL && core_buf_init(out, words->place, sizeof words->place);
}

static core_str_t face_words_done(const core_buf_t *out) {
    return core_buf_overflow(out) ? (core_str_t){NULL, 0} : core_buf_str(out);
}

static void face_put_decimal(core_buf_t *out, uint64_t value, uint32_t decimals) {
    uint64_t one = 1;
    for (uint32_t place = 0; place < decimals; place++) one *= FACE_TEN;
    face_put_grouped(out, value / one);
    if (decimals > 0) core_buf_put_char(out, '.');
    while (one > 1) {
        one /= FACE_TEN;
        core_buf_put_char(out, face_digits[value / one % FACE_TEN]);
    }
}

core_str_t face_words_decimal(face_words *words, int64_t value, uint32_t decimals) {
    core_buf_t out;
    if (decimals > FACE_WORDS_DECIMALS_MOST || !face_words_open(words, &out)) return (core_str_t){NULL, 0};
    face_put_decimal(&out, face_put_sign(&out, value), decimals);
    return face_words_done(&out);
}

core_str_t face_words_number(face_words *words, int64_t value) {
    return face_words_decimal(words, value, 0);
}

core_str_t face_words_money(face_words *words, int64_t cents) {
    core_buf_t out;
    if (!face_words_open(words, &out)) return (core_str_t){NULL, 0};
    face_put_decimal(&out, face_put_sign(&out, cents), FACE_CENTS_DECIMALS);
    core_buf_put_str(&out, core_str_from_cstr(face_euro_sign));
    return face_words_done(&out);
}

static bool face_put_day(core_buf_t *out, int32_t today, int64_t day) {
    char shown[WORDS_DAY_BYTES];
    char date[WORDS_DATE_BYTES];
    char now[WORDS_DATE_BYTES];
    if (day < WORDS_FIRST_DAY || day > WORDS_LAST_DAY) return false;
    core_str_t year = {date, words_date_text(day, date, sizeof date)};
    core_str_t this_year = {now, words_date_text(today, now, sizeof now)};
    if (year.len != WORDS_DATE_BYTES || this_year.len != WORDS_DATE_BYTES) return false;
    year.len = FACE_YEAR_BYTES;
    this_year.len = FACE_YEAR_BYTES;
    core_buf_put_str(out, (core_str_t){shown, words_day_text(day, shown, sizeof shown)});
    if (core_str_eq(year, this_year)) return true;
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, year);
    return true;
}

core_str_t face_words_day(face_words *words, int64_t day) {
    core_buf_t out;
    if (!face_words_open(words, &out) || !face_put_day(&out, words->today, day)) return (core_str_t){NULL, 0};
    return face_words_done(&out);
}

core_str_t face_words_clock(face_words *words, int64_t minutes) {
    core_buf_t out;
    if (minutes < 0 || minutes >= FACE_WORDS_CLOCK_MINUTES || !face_words_open(words, &out)) return (core_str_t){NULL, 0};
    face_put_pair(&out, (uint64_t)minutes / FACE_HOUR_MINUTES);
    core_buf_put_char(&out, ':');
    face_put_pair(&out, (uint64_t)minutes % FACE_HOUR_MINUTES);
    return face_words_done(&out);
}

core_str_t face_words_moment(face_words *words, int64_t utc) {
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t out;
    if (utc < 0 || utc / FACE_DAY_S >= WORDS_LAST_DAY || !face_words_open(words, &out)) return (core_str_t){NULL, 0};
    if (!face_put_day(&out, words->today, eutime_local_day(utc, words->base_offset_s))) return (core_str_t){NULL, 0};
    core_buf_put_str(&out, core_str_from_cstr(", "));
    core_buf_put_str(&out, (core_str_t){clock, words_clock_text(utc, words->base_offset_s, clock, sizeof clock)});
    return face_words_done(&out);
}

core_str_t face_words_told(void *context, uint8_t kind, int64_t value) {
    face_words *words = context;
    switch (kind) {
    case ROWS_COLUMN_NUMBER: return face_words_number(words, value);
    case ROWS_COLUMN_MONEY: return face_words_money(words, value);
    case ROWS_COLUMN_DAY: return face_words_day(words, value);
    case ROWS_COLUMN_MOMENT: return face_words_moment(words, value);
    case ROWS_COLUMN_CLOCK: return face_words_clock(words, value);
    case ROWS_PLAIN_DAY: return face_words_plain(words, ROWS_COLUMN_DAY, value);
    case ROWS_PLAIN_MOMENT: return face_words_plain(words, ROWS_COLUMN_MOMENT, value);
    case ROWS_PLAIN_CLOCK: return face_words_clock(words, value);
    default: return (core_str_t){NULL, 0};
    }
}

static bool face_put_plain_day(core_buf_t *out, int64_t day) {
    char date[WORDS_DATE_BYTES];
    if (day < WORDS_FIRST_DAY || day > WORDS_LAST_DAY) return false;
    core_buf_put_str(out, (core_str_t){date, words_date_text(day, date, sizeof date)});
    return true;
}

static core_str_t face_plain_day(face_words *words, int64_t day) {
    core_buf_t out;
    if (!face_words_open(words, &out) || !face_put_plain_day(&out, day)) return (core_str_t){NULL, 0};
    return face_words_done(&out);
}

static core_str_t face_plain_moment(face_words *words, int64_t utc) {
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t out;
    if (utc < 0 || utc / FACE_DAY_S >= WORDS_LAST_DAY || !face_words_open(words, &out)) return (core_str_t){NULL, 0};
    if (!face_put_plain_day(&out, eutime_local_day(utc, words->base_offset_s))) return (core_str_t){NULL, 0};
    core_buf_put_char(&out, 'T');
    core_buf_put_str(&out, (core_str_t){clock, words_clock_text(utc, words->base_offset_s, clock, sizeof clock)});
    return face_words_done(&out);
}

core_str_t face_words_plain(void *context, uint8_t kind, int64_t value) {
    face_words *words = context;
    if (kind == ROWS_COLUMN_DAY) return face_plain_day(words, value);
    if (kind == ROWS_COLUMN_MOMENT) return face_plain_moment(words, value);
    return kind == ROWS_COLUMN_CLOCK ? face_words_clock(words, value) : (core_str_t){NULL, 0};
}
