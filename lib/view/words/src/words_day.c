#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { DAYS_IN_WEEK = 7, THURSDAY_FROM_MONDAY = 3, YEAR_DIGITS = 4, MONTH_AT = 5, DAY_AT = 8, TEN = 10 };

static const char *const words_weekdays[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

static const char *const words_month_names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                               "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static const char *const words_long_weekdays[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};

static const char *const words_long_month_names[] = {"January", "February", "March", "April", "May", "June",
                                                     "July", "August", "September", "October", "November", "December"};

static unsigned words_pair(const char *digits) {
    unsigned tens = (unsigned)(unsigned char)digits[0];
    unsigned ones = (unsigned)(unsigned char)digits[1];
    return (tens - (unsigned)'0') * TEN + ones - (unsigned)'0';
}

static int32_t words_weekday_of(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text((core_str_t){date, WORDS_DATE_BYTES}, &day)) return 0;
    return (day + THURSDAY_FROM_MONDAY) % DAYS_IN_WEEK;
}

size_t words_day_text(int64_t day, char *place, size_t capacity) {
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    if (place == NULL || capacity < WORDS_DAY_BYTES || words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return 0;
    if (!core_buf_init(&out, place, capacity)) return 0;
    core_buf_put_str(&out, core_str_from_cstr(words_weekdays[words_weekday_of(date)]));
    core_buf_put_char(&out, ' ');
    core_buf_put_u64(&out, words_pair(date + DAY_AT));
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, core_str_from_cstr(words_month_names[words_pair(date + MONTH_AT) - 1u]));
    return core_buf_str(&out).len;
}

size_t words_long_day_text(int64_t day, char *place, size_t capacity) {
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    if (place == NULL || capacity < WORDS_LONG_DAY_BYTES || words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return 0;
    if (!core_buf_init(&out, place, capacity)) return 0;
    core_buf_put_str(&out, core_str_from_cstr(words_long_weekdays[words_weekday_of(date)]));
    core_buf_put_char(&out, ' ');
    core_buf_put_u64(&out, words_pair(date + DAY_AT));
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, core_str_from_cstr(words_long_month_names[words_pair(date + MONTH_AT) - 1u]));
    return core_buf_str(&out).len;
}

size_t words_other_year(int64_t day, int64_t today, char *place, size_t capacity) {
    char date[WORDS_DATE_BYTES];
    char this_date[WORDS_DATE_BYTES];
    core_buf_t out;
    if (words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return 0;
    if (words_date_text(today, this_date, sizeof this_date) != WORDS_DATE_BYTES) return 0;
    if (memcmp(date, this_date, YEAR_DIGITS) == 0) return 0;
    if (place == NULL || capacity < WORDS_YEAR_BYTES || !core_buf_init(&out, place, capacity)) return 0;
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, (core_str_t){date, YEAR_DIGITS});
    return core_buf_str(&out).len;
}

const char *words_near_day(int64_t day, int64_t today) {
    if (day == today) return "Today";
    return today < day && day == today + 1 ? "Tomorrow" : NULL;
}

int32_t words_shown_day(int64_t now_utc, int32_t base_offset_s) {
    int32_t day = eutime_local_day(now_utc, base_offset_s);
    return now_utc < eutime_local_to_utc(day, WORDS_NIGHT_OVER_S, base_offset_s) ? day - 1 : day;
}

int32_t words_span_day(words_span span, int64_t now_utc, int32_t base_offset_s) {
    bool running = span.start_utc <= now_utc && now_utc < span.end_utc;
    return words_shown_day(running ? now_utc : span.start_utc, base_offset_s);
}

const char *words_near_span(words_span span, int64_t now_utc, int32_t base_offset_s) {
    int32_t day = words_span_day(span, now_utc, base_offset_s);
    int32_t shown = words_shown_day(now_utc, base_offset_s);
    int32_t first = words_shown_day(span.start_utc, base_offset_s);
    if (day != shown) return words_near_day(day, shown);
    return span.start_utc < eutime_local_to_utc(first, WORDS_EVENING_FROM_S, base_offset_s) ? "Today" : "Tonight";
}
