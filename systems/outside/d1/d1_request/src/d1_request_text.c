#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

enum {
    CLOCK_AT = D1_REQUEST_DAY_TEXT_BYTES + 1,
    MILLIS_AT = EUTIME_STAMP_TEXT_BYTES + 1,
    LAST_DAY = 84005,
    HUNDRED = 100,
    COLON_AT = 2,
    MINUTE_AT = COLON_AT + 1
};

static const int64_t ms_per_day = 86400000;
static const uint8_t uuid_dash_at[4] = {8, 13, 18, 23};
static const uint8_t uuid_byte_at[D1_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};

size_t d1_request_uuid_text(const uint8_t identity[D1_ID_BYTES], char out[D1_REQUEST_UUID_ROOM]) {
    for (size_t dash = 0; dash < sizeof uuid_dash_at; dash++) out[uuid_dash_at[dash]] = '-';
    for (size_t place = 0; place < D1_ID_BYTES; place++) {
        core_hex_write(out + uuid_byte_at[place], identity + place, 1);
    }
    out[D1_REQUEST_UUID_TEXT_BYTES] = '\0';
    return D1_REQUEST_UUID_TEXT_BYTES;
}

static const char decimal_digits[] = "0123456789";

static void put_two(char *out, int64_t value) {
    out[0] = decimal_digits[value / CORE_DECIMAL_BASE];
    out[1] = decimal_digits[value % CORE_DECIMAL_BASE];
}

size_t d1_request_key_text(int64_t millis, char out[D1_REQUEST_KEY_TEXT_BYTES]) {
    int64_t day;
    int64_t rest;
    if (out == NULL || millis < 0 || millis >= (LAST_DAY + 1) * ms_per_day) return 0;
    day = millis / ms_per_day;
    rest = millis % ms_per_day;
    if (eutime_day_to_text(core_clamp_i32(day), out, D1_REQUEST_DAY_TEXT_BYTES) != D1_REQUEST_DAY_TEXT_BYTES) return 0;
    out[D1_REQUEST_DAY_TEXT_BYTES] = 'T';
    if (eutime_clock_to_text(core_clamp_i32(rest / CORE_MILLIS_PER_SECOND), out + CLOCK_AT, EUTIME_CLOCK_TEXT_BYTES) == 0) return 0;
    out[EUTIME_STAMP_TEXT_BYTES] = '.';
    out[MILLIS_AT] = decimal_digits[rest % CORE_MILLIS_PER_SECOND / HUNDRED];
    put_two(out + MILLIS_AT + 1, rest % HUNDRED);
    return D1_REQUEST_KEY_TEXT_BYTES;
}

size_t d1_request_utc_text(int64_t utc, char out[D1_REQUEST_UTC_TEXT_BYTES]) {
    char key[D1_REQUEST_KEY_TEXT_BYTES];
    if (utc < 0 || utc >= (LAST_DAY + 1) * (int64_t)CORE_SECONDS_PER_DAY) return 0;
    if (d1_request_key_text(utc * CORE_MILLIS_PER_SECOND, key) != D1_REQUEST_KEY_TEXT_BYTES) return 0;
    memcpy(out, key, EUTIME_STAMP_TEXT_BYTES);
    out[EUTIME_STAMP_TEXT_BYTES] = 'Z';
    return D1_REQUEST_UTC_TEXT_BYTES;
}

bool d1_request_clock_text(uint16_t minutes, char out[D1_REQUEST_CLOCK_TEXT_BYTES]) {
    if (minutes > D1_REQUEST_ARRIVAL_MAX) return false;
    put_two(out, minutes / CORE_MINUTES_PER_HOUR);
    out[COLON_AT] = ':';
    put_two(out + MINUTE_AT, minutes % CORE_MINUTES_PER_HOUR);
    return true;
}

core_str_t d1_request_table_text(const char table[RESERVATIONS_TABLE_BYTES]) {
    size_t len = 0;
    while (len < RESERVATIONS_TABLE_BYTES && table[len] != '\0') len++;
    return (core_str_t){table, len};
}

typedef struct email_room {
    char *bytes;
    size_t cap;
    size_t len;
} email_room;

static bool put_lower(email_room *room, core_str_t part, bool drop_dots) {
    for (size_t place = 0; place < part.len; place++) {
        if (drop_dots && part.ptr[place] == '.') continue;
        if (room->len == room->cap) return false;
        room->bytes[room->len] = core_ascii_lower(part.ptr[place]);
        room->len++;
    }
    return true;
}

static bool same_lower(core_str_t text, const char *literal) {
    size_t len = strlen(literal);
    if (text.len != len) return false;
    for (size_t place = 0; place < len; place++) {
        if (core_ascii_lower(text.ptr[place]) != literal[place]) return false;
    }
    return true;
}

static size_t single_at(core_str_t text) {
    size_t found = CORE_NPOS;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '@') continue;
        if (found != CORE_NPOS) return CORE_NPOS;
        found = place;
    }
    return found;
}

static bool put_normalized(core_str_t email, size_t at_sign, email_room *room) {
    core_str_t local = {email.ptr, at_sign};
    core_str_t domain = {email.ptr + at_sign + 1, email.len - at_sign - 1};
    size_t plus = core_str_find(local, core_str_from_cstr("+"));
    bool gmail = same_lower(domain, "gmail.com") || same_lower(domain, "googlemail.com");
    if (plus != CORE_NPOS) local.len = plus;
    if (!put_lower(room, local, gmail) || room->len == room->cap) return false;
    room->bytes[room->len] = '@';
    room->len++;
    return put_lower(room, domain, false);
}

size_t d1_request_normalized_email(core_str_t email, char *out, size_t cap) {
    core_str_t trimmed;
    size_t at_sign;
    email_room room = {.bytes = out, .cap = cap, .len = 0};
    bool fits;
    if (out == NULL || email.ptr == NULL) return 0;
    trimmed = core_str_trim(email);
    at_sign = single_at(trimmed);
    if (at_sign != CORE_NPOS && at_sign > 0 && at_sign + 1 < trimmed.len) {
        fits = put_normalized(trimmed, at_sign, &room);
    } else {
        fits = put_lower(&room, trimmed, false);
    }
    return fits ? room.len : 0;
}
