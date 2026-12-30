#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    ASK_DATE_PAIR_DIGITS = 2,
    ASK_DATE_YEAR_DIGITS = 4,
    ASK_DATE_NAME_BYTES = 3,
    ASK_DATE_DAY_AT = sizeof "Ddd, " - 1,
    ASK_DATE_MONTH_AT = sizeof "Ddd, 00 " - 1,
    ASK_DATE_YEAR_AT = sizeof "Ddd, 00 Mmm " - 1,
    ASK_DATE_HOUR_AT = sizeof "Ddd, 00 Mmm 0000 " - 1,
    ASK_DATE_MINUTE_AT = sizeof "Ddd, 00 Mmm 0000 00:" - 1,
    ASK_DATE_SECOND_AT = sizeof "Ddd, 00 Mmm 0000 00:00:" - 1
};

static const int64_t ask_date_end_utc = 4102444800;

static void ask_date_digits(char *out, uint32_t value, uint32_t count) {
    uint32_t rest = value;
    for (uint32_t index = count; index > 0u; index--) {
        out[index - 1u] = "0123456789"[rest % CORE_DECIMAL_BASE];
        rest /= CORE_DECIMAL_BASE;
    }
}

static void ask_date_day(char *out, int32_t day_number) {
    static const char weekdays[] = "MonTueWedThuFriSatSun";
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(day_number, &year, &month, &day);
    memcpy(out, weekdays + (size_t)posting_zone_weekday(day_number) * ASK_DATE_NAME_BYTES, ASK_DATE_NAME_BYTES);
    ask_date_digits(out + ASK_DATE_DAY_AT, day, ASK_DATE_PAIR_DIGITS);
    memcpy(out + ASK_DATE_MONTH_AT, months + ((size_t)month - 1u) * ASK_DATE_NAME_BYTES, ASK_DATE_NAME_BYTES);
    ask_date_digits(out + ASK_DATE_YEAR_AT, (uint32_t)year, ASK_DATE_YEAR_DIGITS);
}

bool posting_picture_ask_date(int64_t utc_s, char out[POSTING_PICTURE_ASK_DATE_BYTES]) {
    const int64_t days = utc_s / POSTING_ZONE_SECONDS_PER_DAY;
    const int64_t rest = utc_s % POSTING_ZONE_SECONDS_PER_DAY;
    uint32_t second;
    int32_t day_number;
    if (utc_s < 0 || utc_s >= ask_date_end_utc) return false;
    if (days < 0 || days > INT32_MAX || rest < 0 || rest > INT32_MAX) return false;
    second = rest & INT32_MAX;
    day_number = days & INT32_MAX;
    memcpy(out, "Ddd, 00 Mmm 0000 00:00:00 GMT", POSTING_PICTURE_ASK_DATE_BYTES);
    ask_date_day(out, day_number);
    ask_date_digits(out + ASK_DATE_HOUR_AT, second / POSTING_ZONE_SECONDS_PER_HOUR, ASK_DATE_PAIR_DIGITS);
    ask_date_digits(out + ASK_DATE_MINUTE_AT, (second / POSTING_ZONE_SECONDS_PER_MINUTE) % CORE_MINUTES_PER_HOUR, ASK_DATE_PAIR_DIGITS);
    ask_date_digits(out + ASK_DATE_SECOND_AT, second % POSTING_ZONE_SECONDS_PER_MINUTE, ASK_DATE_PAIR_DIGITS);
    return true;
}
