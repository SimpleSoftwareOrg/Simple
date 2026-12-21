#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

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
    unsigned char pair[2] = {0u, 0u};
    if (text.ptr == NULL || text.len != EDITORIAL_LANG_BYTES) return false;
    memcpy(pair, text.ptr, 2u);
    return pair[0] >= 'a' && pair[0] <= 'z' && pair[1] >= 'a' && pair[1] <= 'z';
}

static bool posting_values_printable_ascii(core_str_t text) {
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text.ptr + idx, 1u);
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

bool posting_values_valid_https_url(core_str_t text) {
    unsigned char lead = 0u;
    if (text.ptr == NULL || text.len < 9u || text.len > EDITORIAL_IMAGE_BASE_MAX) return false;
    if (memcmp(text.ptr, "https://", 8u) != 0) return false;
    memcpy(&lead, text.ptr + 8u, 1u);
    return lead != '/' && lead != '?' && lead != '#' && posting_values_printable_ascii(text);
}

bool posting_values_valid_route_val(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_ROUTE_ID_BYTES_MAX) return false;
    return posting_values_printable_ascii(text);
}

static size_t posting_values_utf8_cont(const unsigned char *buf, size_t need) {
    for (size_t idx = 1u; idx < need; idx++) {
        if ((buf[idx] & 0xC0u) != 0x80u) return 0u;
    }
    return need;
}

static size_t posting_values_utf8_three(const unsigned char *buf, size_t avail) {
    if (avail < 3u) return 0u;
    if ((buf[0] == 0xE0u && buf[1] < 0xA0u) || (buf[0] == 0xEDu && buf[1] > 0x9Fu)) return 0u;
    return posting_values_utf8_cont(buf, 3u);
}

static size_t posting_values_utf8_four(const unsigned char *buf, size_t avail) {
    if (avail < 4u) return 0u;
    if ((buf[0] == 0xF0u && buf[1] < 0x90u) || (buf[0] == 0xF4u && buf[1] > 0x8Fu)) return 0u;
    return posting_values_utf8_cont(buf, 4u);
}

static size_t posting_values_utf8_wide(const unsigned char *buf, size_t avail) {
    if (buf[0] >= 0xE0u && buf[0] <= 0xEFu) return posting_values_utf8_three(buf, avail);
    if (buf[0] >= 0xF0u && buf[0] <= 0xF4u) return posting_values_utf8_four(buf, avail);
    return 0u;
}

static size_t posting_values_utf8_step(const char *text, size_t len, size_t pos) {
    unsigned char buf[4] = {0u, 0u, 0u, 0u};
    size_t avail = len - pos < 4u ? len - pos : 4u;
    memcpy(buf, text + pos, avail);
    if (buf[0] < 0x80u) return buf[0] == 0u ? 0u : 1u;
    if (buf[0] >= 0xC2u && buf[0] <= 0xDFu && avail >= 2u) return posting_values_utf8_cont(buf, 2u);
    return posting_values_utf8_wide(buf, avail);
}

bool posting_values_valid_term_text(core_str_t text) {
    size_t pos = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > EDITORIAL_RULE_TERM_MAX) return false;
    while (pos < text.len) {
        unsigned char byte = 0u;
        size_t width = posting_values_utf8_step(text.ptr, text.len, pos);
        memcpy(&byte, text.ptr + pos, 1u);
        if (width == 0u || byte < 0x20u || byte == 0x7Fu) return false;
        pos += width;
    }
    return true;
}

static uint8_t posting_values_hex_digit(unsigned char byte) {
    uint32_t value = 255u;
    uint8_t out = 255u;
    if (byte >= '0' && byte <= '9') value = (uint32_t)byte - '0';
    if (byte >= 'a' && byte <= 'f') value = (uint32_t)byte - 'a' + 10u;
    memcpy(&out, &value, 1u);
    return out;
}

bool posting_values_parse_hex_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (text.ptr == NULL || text.len != EDITORIAL_ID_BYTES * 2u) return false;
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        unsigned char pair[2] = {0u, 0u};
        uint32_t combined;
        memcpy(pair, text.ptr + idx * 2u, 2u);
        uint8_t high_nib = posting_values_hex_digit(pair[0]);
        uint8_t low_nib = posting_values_hex_digit(pair[1]);
        if (high_nib == 255u || low_nib == 255u) return false;
        combined = ((uint32_t)high_nib << 4) | (uint32_t)low_nib;
        memcpy(&out[idx], &combined, 1u);
    }
    return true;
}

void posting_values_hash_bytes(const void *bytes, size_t len, uint8_t out[EDITORIAL_HASH_BYTES]) {
    memset(out, 0, EDITORIAL_HASH_BYTES);
    (void)sha256_of(bytes, len, out);
}

static bool posting_values_month_ok(uint8_t month, uint8_t hour) {
    return month >= 1u && month <= 12u && hour <= 23u;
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

static unsigned char posting_values_lower_byte(const char *text, size_t pos) {
    unsigned char byte = 0u;
    memcpy(&byte, text + pos, 1u);
    if (byte >= 'A' && byte <= 'Z') {
        uint32_t lowered = (uint32_t)byte + 32u;
        memcpy(&byte, &lowered, 1u);
    }
    return byte;
}

bool posting_values_same_email(const char *left, uint32_t left_len, const char *right, uint32_t right_len) {
    if (left_len != right_len || left_len < POSTING_VALUES_EMAIL_MIN || left_len > POSTING_VALUES_EMAIL_MAX) {
        return false;
    }
    for (size_t pos = 0u; pos < left_len; pos++) {
        if (posting_values_lower_byte(left, pos) != posting_values_lower_byte(right, pos)) return false;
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
