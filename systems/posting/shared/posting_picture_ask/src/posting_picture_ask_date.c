#include <string.h>

#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const int64_t ask_date_end_utc = 4102444800;

static void ask_date_digits(char *out, uint32_t value, uint32_t count) {
    uint32_t rest = value;
    for (uint32_t index = count; index > 0u; index--) {
        out[index - 1u] = "0123456789"[rest % 10u];
        rest /= 10u;
    }
}

static void ask_date_day(char *out, int32_t day_number) {
    static const char weekdays[] = "MonTueWedThuFriSatSun";
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(day_number, &year, &month, &day);
    memcpy(out, weekdays + (size_t)posting_zone_weekday(day_number) * 3u, 3u);
    ask_date_digits(out + 5, day, 2u);
    memcpy(out + 8, months + ((size_t)month - 1u) * 3u, 3u);
    ask_date_digits(out + 12, (uint32_t)year, 4u);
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
    ask_date_digits(out + 17, second / POSTING_ZONE_SECONDS_PER_HOUR, 2u);
    ask_date_digits(out + 20, (second / POSTING_ZONE_SECONDS_PER_MINUTE) % 60u, 2u);
    ask_date_digits(out + 23, second % POSTING_ZONE_SECONDS_PER_MINUTE, 2u);
    return true;
}
