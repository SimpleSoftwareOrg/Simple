#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/units.h"
#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

bool manual_ask_all_zero(const void *bytes, size_t len) {
    const unsigned char *ptr = bytes;
    for (size_t idx = 0u; idx < len; idx++) {
        if (ptr[idx] != 0u) return false;
    }
    return true;
}

bool manual_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes) {
    return core_hex_read(out, text, out_bytes) && !manual_ask_all_zero(out, out_bytes);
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
    return head->time_us / CORE_MICROS_PER_SECOND;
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
