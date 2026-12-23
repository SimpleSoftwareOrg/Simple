#include <string.h>

#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

static const char MANUAL_ASK_HEX[16] = "0123456789abcdef";

bool manual_ask_all_zero(const void *bytes, size_t len) {
    const unsigned char *ptr = bytes;
    for (size_t idx = 0u; idx < len; idx++) {
        if (ptr[idx] != 0u) return false;
    }
    return true;
}

static bool manual_ask_hex_nibble(unsigned char byte, uint8_t *out) {
    if (byte >= '0' && byte <= '9') return manual_ask_narrow_u8((uint64_t)(byte - '0'), out);
    if (byte >= 'a' && byte <= 'f') return manual_ask_narrow_u8((uint64_t)(byte - 'a' + 10), out);
    return false;
}

bool manual_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes) {
    if (text.ptr == NULL || text.len != out_bytes * 2u || out == NULL) return false;
    for (size_t idx = 0u; idx < out_bytes; idx++) {
        uint8_t high = 0u;
        uint8_t low = 0u;
        if (!manual_ask_hex_nibble((unsigned char)text.ptr[idx * 2u], &high)) return false;
        if (!manual_ask_hex_nibble((unsigned char)text.ptr[idx * 2u + 1u], &low)) return false;
        uint32_t joined = ((uint32_t)high << 4u) | (uint32_t)low;
        if (!manual_ask_narrow_u8(joined, &out[idx])) return false;
    }
    return !manual_ask_all_zero(out, out_bytes);
}

void manual_ask_format_hex(const uint8_t *bytes, size_t len, char *out) {
    for (size_t idx = 0u; idx < len; idx++) {
        out[idx * 2u] = MANUAL_ASK_HEX[(bytes[idx] >> 4u) & 0x0Fu];
        out[idx * 2u + 1u] = MANUAL_ASK_HEX[bytes[idx] & 0x0Fu];
    }
}

bool manual_ask_narrow_u8(uint64_t value, uint8_t *out) {
    if (value > UINT8_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool manual_ask_narrow_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool manual_ask_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

int64_t manual_ask_now_utc(const ev_head *head) {
    if (head == NULL || head->time_us <= 0) return 0;
    return head->time_us / 1000000;
}

manual_ask_site manual_ask_limits_of(const manual_ask_state *state, uint8_t channel) {
    manual_ask_site none = {0};
    if (state == NULL || channel == 0u || channel > ASSIST_CHANNELS_MAX) return none;
    return state->sites[channel - 1u];
}

core_str_t manual_ask_site_name(const manual_ask_state *state, uint8_t channel) {
    const manual_ask_site *site;
    if (state == NULL || channel == 0u || channel > ASSIST_CHANNELS_MAX) return (core_str_t){"", 0u};
    site = &state->sites[channel - 1u];
    if (site->used == 0u || site->len > MANUAL_ASK_SITE_NAME_MAX) return (core_str_t){"", 0u};
    return (core_str_t){site->name, site->len};
}
