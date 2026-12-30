#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char POSTING_VALUES_HTTPS[] = "https://";
enum { POSTING_VALUES_HTTPS_BYTES = sizeof POSTING_VALUES_HTTPS - 1u, POSTING_VALUES_MONTH_LAST = 12, POSTING_VALUES_HOUR_LAST = 23 };

bool posting_values_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

bool posting_values_narrow_u8(uint64_t value, uint8_t *out) {
    if (out == NULL || value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_values_narrow_u16(uint64_t value, uint16_t *out) {
    if (out == NULL || value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_values_narrow_u32(uint64_t value, uint32_t *out) {
    if (out == NULL || value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_values_narrow_i32(int64_t value, int32_t *out) {
    uint64_t mag64 = 0u;
    uint32_t mag = 0u;
    int32_t signed_val = 0;
    if (out == NULL || value < INT32_MIN || value > INT32_MAX) return false;
    if (value == INT32_MIN) { *out = INT32_MIN; return true; }
    mag64 = value >= 0 ? (uint64_t)value : (0u - (uint64_t)value);
    memcpy(&mag, &mag64, sizeof mag);
    memcpy(&signed_val, &mag, sizeof signed_val);
    *out = value >= 0 ? signed_val : -signed_val;
    return true;
}

static bool posting_values_name_byte_ok(unsigned char byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return true;
    return byte == '_' || byte == '-';
}

bool posting_values_valid_name(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_CHANNEL_NAME_MAX) return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (!posting_values_name_byte_ok(byte)) return false;
    }
    return true;
}

bool posting_values_valid_lang(core_str_t text) {
    unsigned char pair[EDITORIAL_LANG_BYTES] = {0u, 0u};
    if (text.ptr == NULL || text.len != sizeof pair) return false;
    memcpy(pair, text.ptr, sizeof pair);
    return pair[0] >= 'a' && pair[0] <= 'z' && pair[1] >= 'a' && pair[1] <= 'z';
}

static bool posting_values_printable_ascii(core_str_t text) {
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (!core_ascii_visible(byte)) return false;
    }
    return true;
}

bool posting_values_valid_https_url(core_str_t text) {
    unsigned char lead = 0u;
    if (text.ptr == NULL || text.len <= POSTING_VALUES_HTTPS_BYTES || text.len > EDITORIAL_IMAGE_BASE_MAX) return false;
    if (memcmp(text.ptr, POSTING_VALUES_HTTPS, POSTING_VALUES_HTTPS_BYTES) != 0) return false;
    memcpy(&lead, text.ptr + POSTING_VALUES_HTTPS_BYTES, 1u);
    return lead != '/' && lead != '?' && lead != '#' && posting_values_printable_ascii(text);
}

bool posting_values_valid_route_val(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_ROUTE_ID_BYTES_MAX) return false;
    return posting_values_printable_ascii(text);
}

bool posting_values_valid_term_text(core_str_t text) {
    size_t pos = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_RULE_TERM_MAX) return false;
    while (pos < text.len) {
        const unsigned char *sign = (const unsigned char *)text.ptr + pos;
        size_t width = json_utf8_seq_len(sign, text.len - pos);
        if (width == 0u || core_ascii_control(*sign)) return false;
        pos += width;
    }
    return true;
}

bool posting_values_parse_hex_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]) {
    return core_hex_read(out, text, EDITORIAL_ID_BYTES);
}

void posting_values_hash_bytes(const void *bytes, size_t len, uint8_t out[EDITORIAL_HASH_BYTES]) {
    memset(out, 0, EDITORIAL_HASH_BYTES);
    (void)sha256_of(bytes, len, out);
}

static bool posting_values_month_ok(uint8_t month, uint8_t hour) {
    return month >= 1u && month <= POSTING_VALUES_MONTH_LAST && hour <= POSTING_VALUES_HOUR_LAST;
}

static bool posting_values_offset_ok(int32_t offset_s) {
    return offset_s >= -EDITORIAL_RULE_OFFSET_LIMIT_S && offset_s <= EDITORIAL_RULE_OFFSET_LIMIT_S;
}

bool posting_values_zone_valid(const editorial_rule_zone_set *zone) {
    if (!posting_values_offset_ok(zone->std_offset_s) || !posting_values_offset_ok(zone->dst_offset_s)) return false;
    if (zone->dst_start_month == 0u && zone->dst_end_month == 0u) {
        return zone->std_offset_s == zone->dst_offset_s && zone->dst_start_hour_utc == 0u && zone->dst_end_hour_utc == 0u;
    }
    return posting_values_month_ok(zone->dst_start_month, zone->dst_start_hour_utc) &&
           posting_values_month_ok(zone->dst_end_month, zone->dst_end_hour_utc) &&
           zone->dst_start_month != zone->dst_end_month;
}

bool posting_values_same_email(const char *left, uint32_t left_len, const char *right, uint32_t right_len) {
    if (left_len != right_len || left_len < POSTING_VALUES_EMAIL_MIN || left_len > POSTING_VALUES_EMAIL_MAX) {
        return false;
    }
    for (size_t pos = 0u; pos < left_len; pos++) {
        if (core_ascii_lower(left[pos]) != core_ascii_lower(right[pos])) return false;
    }
    return true;
}

bool posting_values_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

bool posting_values_want_section(uint8_t section, uint8_t target) {
    return section == EDITORIAL_SETUP_SECTION_ALL || section == target;
}

bool posting_values_owner_len_ok(uint8_t count, const uint8_t *lens, uint32_t idx) {
    if (idx < count) return lens[idx] >= POSTING_VALUES_EMAIL_MIN && lens[idx] <= POSTING_VALUES_EMAIL_MAX;
    return lens[idx] == 0u;
}
