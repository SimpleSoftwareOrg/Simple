#include <string.h>

#include "tools/postshadow/src/postshadow_internal.h"

enum {
    WEEK_TEXT_BYTES = 10,
    WEEK_MSG_BUF = 96,
    WEEK_INVALID_DIGIT = 255
};

static bool postshadow_week_digits(const char *text, size_t count, uint32_t *out) {
    uint32_t total = 0;
    for (size_t index = 0; index < count; index++) {
        uint8_t digit = postshadow_digit_value((unsigned char)text[index]);
        if (digit == WEEK_INVALID_DIGIT) return false;
        total = total * 10u + digit;
    }
    *out = total;
    return true;
}

static bool postshadow_week_u8_from_u32(uint32_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    *out = (uint8_t)(value & 0xffu);
    return true;
}

static void postshadow_put_two(char *dst, uint8_t value) {
    dst[0] = (char)('0' + (value / 10u));
    dst[1] = (char)('0' + (value % 10u));
}

void postshadow_format_date(int32_t local_day, char out[POSTSHADOW_DATE_TEXT_BYTES]) {
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day_num = 0;
    uint32_t year_mag;
    posting_zone_civil_from_day(local_day, &year, &month, &day_num);
    year_mag = year > 0 ? (uint32_t)year : 0u;
    out[0] = (char)('0' + ((year_mag / 1000u) % 10u));
    out[1] = (char)('0' + ((year_mag / 100u) % 10u));
    out[2] = (char)('0' + ((year_mag / 10u) % 10u));
    out[3] = (char)('0' + (year_mag % 10u));
    out[4] = '-';
    postshadow_put_two(out + 5, month);
    out[7] = '-';
    postshadow_put_two(out + 8, day_num);
    out[10] = '\0';
}

posting_zone_setting postshadow_zone_from_rules(const rules_state *rules) {
    posting_zone_setting zone = {0};
    if (rules == NULL || rules->zone_set == 0) return zone;
    zone.std_offset_s = rules->zone.std_offset_s;
    zone.dst_offset_s = rules->zone.dst_offset_s;
    zone.dst_start_month = rules->zone.dst_start.month;
    zone.dst_start_hour_utc = rules->zone.dst_start.hour_utc;
    zone.dst_end_month = rules->zone.dst_end.month;
    zone.dst_end_hour_utc = rules->zone.dst_end.hour_utc;
    return zone;
}

bool postshadow_week_monday_from_utc(const posting_zone_setting *zone, int64_t utc, int32_t *out_monday) {
    post_local_date local;
    int32_t local_day;
    if (out_monday == NULL) return false;
    if (!posting_zone_local_date(zone, utc, &local)) return false;
    local_day = posting_zone_day_from_civil((int32_t)local.year, local.month, local.day);
    *out_monday = local_day - (int32_t)local.weekday;
    return true;
}

static bool postshadow_valid_ymd(uint32_t year, uint32_t month_raw, uint32_t day_raw, int32_t *out_day) {
    uint8_t month = 0;
    uint8_t day_num = 0;
    if (year < POSTING_ZONE_FIRST_YEAR || year > POSTING_ZONE_LAST_YEAR) return false;
    if (!postshadow_week_u8_from_u32(month_raw, &month)) return false;
    if (!postshadow_week_u8_from_u32(day_raw, &day_num)) return false;
    if (month < 1u || month > 12u || day_num < 1u) return false;
    if (day_num > posting_zone_month_days((int32_t)year, month)) return false;
    *out_day = posting_zone_day_from_civil((int32_t)year, month, day_num);
    return true;
}

static bool postshadow_parse_ymd(const char *text, int32_t *out_day) {
    uint32_t year = 0;
    uint32_t month_raw = 0;
    uint32_t day_raw = 0;
    if (strlen(text) != WEEK_TEXT_BYTES || text[4] != '-' || text[7] != '-') return false;
    if (!postshadow_week_digits(text, 4, &year)) return false;
    if (!postshadow_week_digits(text + 5, 2, &month_raw)) return false;
    if (!postshadow_week_digits(text + 8, 2, &day_raw)) return false;
    return postshadow_valid_ymd(year, month_raw, day_raw, out_day);
}

static bool postshadow_emit_not_monday(postshadow_sink error_sink, int32_t monday_day) {
    static const char prefix[] = "--week must be a Monday; that day belongs to ";
    char message[WEEK_MSG_BUF];
    char date_text[POSTSHADOW_DATE_TEXT_BYTES];
    size_t prefix_len = sizeof prefix - 1u;
    postshadow_format_date(monday_day, date_text);
    memcpy(message, prefix, prefix_len);
    memcpy(message + prefix_len, date_text, POSTSHADOW_DATE_TEXT_BYTES);
    (void)postshadow_emit_cstr(error_sink, message);
    return false;
}

bool postshadow_parse_week_arg(const char *text, int32_t *out_monday, postshadow_sink error_sink) {
    int32_t local_day = 0;
    uint8_t weekday;
    if (text == NULL || out_monday == NULL || !postshadow_parse_ymd(text, &local_day)) {
        (void)postshadow_emit_cstr(error_sink, "invalid --week date; expected YYYY-MM-DD");
        return false;
    }
    weekday = posting_zone_weekday(local_day);
    if (weekday != 0) return postshadow_emit_not_monday(error_sink, local_day - (int32_t)weekday);
    *out_monday = local_day;
    return true;
}

static bool postshadow_parse_channel_number(const char *text, size_t length, uint8_t *out_channel) {
    uint32_t total = 0;
    if (length == 0 || length > 2u) return false;
    if (!postshadow_week_digits(text, length, &total)) return false;
    if (total < 1u || total > EDITORIAL_CHANNELS_MAX) return false;
    *out_channel = (uint8_t)(total & 0xffu);
    return true;
}

static bool postshadow_record_channel_map(postshadow_channel_map *map, uint8_t log_channel, uint8_t exp_channel,
                                          postshadow_sink error_sink) {
    uint8_t log_slot = (uint8_t)(log_channel - 1u);
    uint8_t exp_slot = (uint8_t)(exp_channel - 1u);
    if (map->explicit_log[log_slot] != 0) {
        (void)postshadow_emit_cstr(error_sink, "duplicate log channel in --as");
        return false;
    }
    if (map->count >= EDITORIAL_CHANNELS_MAX) {
        (void)postshadow_emit_cstr(error_sink, "too many --as mappings (max 16)");
        return false;
    }
    map->explicit_log[log_slot] = 1u;
    map->export_of_log[log_slot] = exp_channel;
    if (map->log_of_export[exp_slot] == 0 || log_channel < map->log_of_export[exp_slot]) {
        map->log_of_export[exp_slot] = log_channel;
    }
    map->count += 1u;
    return true;
}

bool postshadow_parse_channel_map_arg(const char *text, postshadow_channel_map *map, postshadow_sink error_sink) {
    const char *equal_sign;
    uint8_t log_channel = 0;
    uint8_t exp_channel = 0;
    if (text == NULL || map == NULL) return false;
    equal_sign = strchr(text, '=');
    if (equal_sign == NULL || strchr(equal_sign + 1, '=') != NULL) {
        (void)postshadow_emit_cstr(error_sink, "invalid --as mapping; expected <log>=<export>");
        return false;
    }
    if (!postshadow_parse_channel_number(text, (size_t)(equal_sign - text), &log_channel) ||
        !postshadow_parse_channel_number(equal_sign + 1, strlen(equal_sign + 1), &exp_channel)) {
        (void)postshadow_emit_cstr(error_sink, "invalid channel number in --as (expected 1..16)");
        return false;
    }
    return postshadow_record_channel_map(map, log_channel, exp_channel, error_sink);
}
