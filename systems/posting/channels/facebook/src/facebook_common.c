#include "systems/posting/channels/facebook/facebook_common.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum {
    DATE_YEAR_START = 0,
    DATE_MONTH_START = 5,
    DATE_DAY_START = 8,
    DATE_HOUR_START = 11,
    DATE_MIN_START = 14,
    DATE_SEC_START = 17,
    DATE_TZ_START = 19,
    DATE_UTC_LEN = 20,
    DATE_COMPACT_TZ_LEN = 24,
    DATE_COLON_TZ_LEN = 25,
    SECONDS_PER_MIN = 60,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_DAY = 86400,
    HOST_MAX_BYTES = 253,
    LABEL_MAX_BYTES = 63,
    PORT_MAX = 65535
};

static bool is_ascii_digit(unsigned char byte_val) {
    return byte_val >= (unsigned char)'0' && byte_val <= (unsigned char)'9';
}

static bool is_host_char(unsigned char byte_val) {
    bool upper = byte_val >= (unsigned char)'A' && byte_val <= (unsigned char)'Z';
    bool lower = byte_val >= (unsigned char)'a' && byte_val <= (unsigned char)'z';
    return upper || lower || is_ascii_digit(byte_val) || byte_val == (unsigned char)'-';
}

bool facebook_is_digits(core_str_t text) {
    if (text.ptr == NULL || text.len == 0) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!is_ascii_digit((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool find_post_split(core_str_t text, bool *seen_split, size_t *split) {
    *seen_split = false;
    *split = 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte_val = (unsigned char)text.ptr[index];
        if (byte_val == (unsigned char)'_' && !*seen_split) {
            *seen_split = true;
            *split = index;
        } else if (!is_ascii_digit(byte_val)) {
            return false;
        }
    }
    return true;
}

bool facebook_is_post_id(core_str_t text) {
    bool seen_split = false;
    size_t split = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > FACEBOOK_POST_ID_MAX_BYTES) return false;
    if (!find_post_split(text, &seen_split, &split)) return false;
    return !seen_split || (split > 0 && split + 1 < text.len);
}

bool facebook_is_compound_post_id(core_str_t text) {
    bool seen_split = false;
    size_t split = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > FACEBOOK_POST_ID_MAX_BYTES) return false;
    if (!find_post_split(text, &seen_split, &split)) return false;
    return seen_split && split > 0 && split + 1 < text.len;
}

bool facebook_is_post_of(core_str_t post_id, core_str_t page_id) {
    if (page_id.len == 0 || !facebook_is_compound_post_id(post_id)) return true;
    return post_id.len > page_id.len && post_id.ptr[page_id.len] == '_' && core_str_starts_with(post_id, page_id);
}

static bool check_url_bytes(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte_val = (unsigned char)text.ptr[index];
        if (byte_val <= 0x20u || byte_val >= 0x7Fu || byte_val == (unsigned char)'\\') return false;
    }
    return true;
}

static bool check_host_byte(unsigned char curr, size_t *label_len, unsigned char prev) {
    if (curr == (unsigned char)'.') {
        if (*label_len == 0 || prev == (unsigned char)'-') return false;
        *label_len = 0;
        return true;
    }
    if (!is_host_char(curr)) return false;
    if (*label_len == 0 && curr == (unsigned char)'-') return false;
    *label_len += 1;
    return *label_len <= LABEL_MAX_BYTES;
}

static bool check_host_name(core_str_t host) {
    size_t label_len = 0;
    unsigned char prev = 0;
    if (host.len == 0 || host.len > HOST_MAX_BYTES) return false;
    for (size_t index = 0; index < host.len; index++) {
        unsigned char curr = (unsigned char)host.ptr[index];
        if (!check_host_byte(curr, &label_len, prev)) return false;
        prev = curr;
    }
    return label_len > 0 && prev != (unsigned char)'-';
}

static bool check_port_text(core_str_t port) {
    uint32_t value = 0;
    if (port.len == 0 || port.len > 5 || (unsigned char)port.ptr[0] == (unsigned char)'0') return false;
    for (size_t index = 0; index < port.len; index++) {
        unsigned char curr = (unsigned char)port.ptr[index];
        if (!is_ascii_digit(curr)) return false;
        value = value * 10u + (uint32_t)(curr - (unsigned char)'0');
    }
    return value >= 1u && value <= PORT_MAX;
}

static bool check_authority(core_str_t auth) {
    size_t colon = auth.len;
    for (size_t index = 0; index < auth.len; index++) {
        unsigned char curr = (unsigned char)auth.ptr[index];
        if (curr == (unsigned char)'@' || curr == (unsigned char)'[') return false;
        if (curr == (unsigned char)':' && colon == auth.len) colon = index;
    }
    if (!check_host_name((core_str_t){auth.ptr, colon})) return false;
    if (colon == auth.len) return true;
    return check_port_text((core_str_t){auth.ptr + colon + 1, auth.len - colon - 1});
}

static size_t find_url_slash(core_str_t text) {
    size_t slash = 8;
    while (slash < text.len && (unsigned char)text.ptr[slash] != (unsigned char)'/') {
        if (text.ptr[slash] == '?' || text.ptr[slash] == '#') return text.len;
        slash += 1;
    }
    return slash;
}

bool facebook_is_https_url(core_str_t text, size_t max_bytes) {
    size_t slash;
    if (text.ptr == NULL || text.len <= 8 || text.len > max_bytes) return false;
    if (memcmp(text.ptr, "https://", 8) != 0 || !check_url_bytes(text)) return false;
    slash = find_url_slash(text);
    return slash < text.len && check_authority((core_str_t){text.ptr + 8, slash - 8});
}

bool facebook_count_utf8_chars(core_str_t text, size_t *char_count) {
    size_t offset = 0;
    size_t total = 0;
    if (char_count == NULL || (text.ptr == NULL && text.len > 0)) return false;
    while (offset < text.len) {
        const unsigned char *cursor = (const unsigned char *)text.ptr + offset;
        size_t step = json_utf8_seq_len(cursor, text.len - offset);
        if (step == 0) return false;
        offset += step;
        total += 1;
    }
    *char_count = total;
    return true;
}

size_t facebook_utf8_cut_len(core_str_t text, size_t max_bytes) {
    size_t offset = 0;
    if (text.ptr == NULL || text.len == 0) return 0;
    while (offset < text.len && offset < max_bytes) {
        const unsigned char *cursor = (const unsigned char *)text.ptr + offset;
        size_t step = json_utf8_seq_len(cursor, text.len - offset);
        if (step == 0 || step > max_bytes - offset) break;
        offset += step;
    }
    return offset;
}

static bool parse_digits(const char *src, size_t count, uint32_t *result) {
    uint32_t value = 0;
    for (size_t index = 0; index < count; index++) {
        unsigned char byte_val = (unsigned char)src[index];
        if (!is_ascii_digit(byte_val)) return false;
        value = value * 10u + (uint32_t)(byte_val - (unsigned char)'0');
    }
    *result = value;
    return true;
}

static bool check_date_separators(const char *src) {
    if (src[4] != '-' || src[7] != '-' || src[10] != 'T') return false;
    return src[13] == ':' && src[16] == ':';
}

static bool parse_date_fields(const char *src, uint32_t date_vals[3], uint32_t time_vals[3]) {
    if (!check_date_separators(src)) return false;
    if (!parse_digits(src + DATE_YEAR_START, 4, &date_vals[0])) return false;
    if (!parse_digits(src + DATE_MONTH_START, 2, &date_vals[1])) return false;
    if (!parse_digits(src + DATE_DAY_START, 2, &date_vals[2])) return false;
    if (!parse_digits(src + DATE_HOUR_START, 2, &time_vals[0])) return false;
    if (!parse_digits(src + DATE_MIN_START, 2, &time_vals[1])) return false;
    return parse_digits(src + DATE_SEC_START, 2, &time_vals[2]);
}

static bool is_leap_year(uint32_t year) {
    return (year % 4u == 0u && year % 100u != 0u) || (year % 400u == 0u);
}

static uint32_t days_in_month(uint32_t year, uint32_t month) {
    static const uint8_t table[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2u && is_leap_year(year)) return 29u;
    return table[month - 1u];
}

static bool check_calendar_bounds(const uint32_t date_vals[3], const uint32_t time_vals[3]) {
    if (date_vals[0] < 1970u || date_vals[0] > 2199u) return false;
    if (date_vals[1] < 1u || date_vals[1] > 12u) return false;
    if (date_vals[2] < 1u || date_vals[2] > days_in_month(date_vals[0], date_vals[1])) return false;
    return time_vals[0] <= 23u && time_vals[1] <= 59u && time_vals[2] <= 59u;
}

static int64_t days_from_civil(uint32_t year, uint32_t month, uint32_t day) {
    int64_t adj_year = (int64_t)year - (month <= 2u ? 1 : 0);
    int64_t era = (adj_year >= 0 ? adj_year : adj_year - 399) / 400;
    int64_t year_of_era = adj_year - era * 400;
    int64_t adj_month = (int64_t)month + (month > 2u ? -3 : 9);
    int64_t day_of_year = (153 * adj_month + 2) / 5 + (int64_t)day - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

static bool read_tz_digits(core_str_t text, uint32_t *hours, uint32_t *mins) {
    const char *zone = text.ptr + DATE_TZ_START;
    if (text.len == DATE_COMPACT_TZ_LEN) {
        return parse_digits(zone + 1, 2, hours) && parse_digits(zone + 3, 2, mins);
    }
    if (text.len == DATE_COLON_TZ_LEN && zone[3] == ':') {
        return parse_digits(zone + 1, 2, hours) && parse_digits(zone + 4, 2, mins);
    }
    return false;
}

static bool parse_tz_offset(core_str_t text, int64_t *offset_s) {
    uint32_t hours = 0;
    uint32_t mins = 0;
    int64_t sign = 1;
    char lead = text.ptr[DATE_TZ_START];
    if (text.len == DATE_UTC_LEN && lead == 'Z') { *offset_s = 0; return true; }
    if (lead == '-') sign = -1;
    else if (lead != '+') return false;
    if (!read_tz_digits(text, &hours, &mins)) return false;
    if (hours > 23u || mins > 59u) return false;
    *offset_s = sign * ((int64_t)hours * SECONDS_PER_HOUR + (int64_t)mins * SECONDS_PER_MIN);
    return true;
}

bool facebook_parse_iso_utc(core_str_t text, int64_t *utc_seconds) {
    uint32_t date_vals[3] = {0, 0, 0};
    uint32_t time_vals[3] = {0, 0, 0};
    int64_t tz_offset = 0;
    int64_t days;
    if (text.ptr == NULL || utc_seconds == NULL || text.len < DATE_UTC_LEN) return false;
    if (!parse_date_fields(text.ptr, date_vals, time_vals)) return false;
    if (!check_calendar_bounds(date_vals, time_vals)) return false;
    if (!parse_tz_offset(text, &tz_offset)) return false;
    days = days_from_civil(date_vals[0], date_vals[1], date_vals[2]);
    *utc_seconds = days * SECONDS_PER_DAY + (int64_t)time_vals[0] * SECONDS_PER_HOUR +
                   (int64_t)time_vals[1] * SECONDS_PER_MIN + (int64_t)time_vals[2] - tz_offset;
    return true;
}
