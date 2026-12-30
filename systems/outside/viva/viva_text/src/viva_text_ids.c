#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/view/argtext/argtext.h"
#include "systems/outside/viva/viva_text/viva_text.h"

enum { UUID_TEXT = 36, HEX_TEXT = CORE_HEX_SIGNS_OF_BYTE * VIVA_TEXT_ID_BYTES, HEX_BASE = 16 };

static const uint8_t uuid_pair_at[VIVA_TEXT_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t uuid_dash_at[] = {8, 13, 18, 23};

static bool hex_pair(const char *text, uint8_t *byte) {
    int32_t high = core_parse_hex_nibble(text[0]);
    int32_t low = core_parse_hex_nibble(text[1]);
    if (high < 0 || low < 0) return false;
    *byte = core_at_most_u8((uint32_t)(high * HEX_BASE + low), UINT8_MAX);
    return true;
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

static bool uuid_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    if (text.len != UUID_TEXT) return false;
    for (size_t place = 0; place < sizeof uuid_dash_at; place++) {
        if (text.ptr[uuid_dash_at[place]] != '-') return false;
    }
    for (size_t place = 0; place < VIVA_TEXT_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + uuid_pair_at[place], &ident[place])) return false;
    }
    return true;
}

static bool hex_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    for (size_t place = 0; place < VIVA_TEXT_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + CORE_HEX_SIGNS_OF_BYTE * place, &ident[place])) return false;
    }
    return true;
}

static bool decimal_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    uint64_t value;
    if (!viva_text_digits_u64(text, &value)) return false;
    memset(ident, 0, VIVA_TEXT_ID_BYTES);
    core_store_le64(ident, value);
    return true;
}

bool viva_text_uuid(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    uint8_t parsed[VIVA_TEXT_ID_BYTES];
    if (text.ptr == NULL || !uuid_bytes(text, parsed) || all_zero(parsed, sizeof parsed)) return false;
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

bool viva_text_account_id(core_str_t text, uint8_t account[VIVA_TEXT_ID_BYTES]) {
    uint8_t parsed[VIVA_TEXT_ID_BYTES];
    if (!argtext_wallet_id_valid(text)) return false;
    if (text.len == UUID_TEXT) {
        if (!uuid_bytes(text, parsed)) return false;
    } else if (text.len == HEX_TEXT) {
        if (!hex_bytes(text, parsed)) return false;
    } else if (!decimal_bytes(text, parsed)) {
        return false;
    }
    if (all_zero(parsed, sizeof parsed)) return false;
    memcpy(account, parsed, sizeof parsed);
    return true;
}
