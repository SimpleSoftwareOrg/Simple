#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/scan/scan.h"

enum { SCAN_BYTE_BITS = 8, SCAN_SEXTET_BITS = 6, SCAN_SEXTET_MASK = 63, SCAN_ALIGNMENTS = 3, SCAN_NIBBLE_BITS = 4 };

typedef enum { SCAN_PLAIN = 0, SCAN_REVERSED, SCAN_HEX, SCAN_BASE64 } scan_form;

typedef struct scan_needle {
    const scan_key *key;
    size_t len;
    size_t first;
    size_t align;
    scan_form form;
} scan_needle;

static const char scan_hex_digits[] = "0123456789abcdef";
static const char scan_sextets[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static unsigned char sextet_at(const scan_needle *needle, size_t index) {
    size_t bit = (needle->first + index) * SCAN_SEXTET_BITS - needle->align * SCAN_BYTE_BITS;
    size_t byte = bit / SCAN_BYTE_BITS;
    size_t shift = bit % SCAN_BYTE_BITS;
    uint32_t pair = (uint32_t)needle->key->bytes[byte] << SCAN_BYTE_BITS;
    if (byte + 1u < needle->key->len) pair |= needle->key->bytes[byte + 1u];
    return (unsigned char)scan_sextets[(pair >> (SCAN_BYTE_BITS + SCAN_BYTE_BITS - SCAN_SEXTET_BITS - shift)) & SCAN_SEXTET_MASK];
}

static unsigned char wanted_at(const scan_needle *needle, size_t index) {
    const scan_key *key = needle->key;
    if (needle->form == SCAN_PLAIN) return key->bytes[index];
    if (needle->form == SCAN_REVERSED) return key->bytes[key->len - 1u - index];
    if (needle->form == SCAN_BASE64) return sextet_at(needle, index);
    unsigned char byte = key->bytes[index / 2u];
    return (unsigned char)scan_hex_digits[index % 2u == 0u ? byte >> SCAN_NIBBLE_BITS : byte & 15];
}

static unsigned char seen_as(const scan_needle *needle, unsigned char byte) {
    if (needle->form == SCAN_HEX && byte >= 'A' && byte <= 'F') return (unsigned char)(byte - 'A' + 'a');
    if (needle->form != SCAN_BASE64) return byte;
    if (byte == '-') return '+';
    return byte == '_' ? '/' : byte;
}

static bool here(const scan_needle *needle, const unsigned char *bytes) {
    for (size_t index = 0; index < needle->len; index++) {
        if (seen_as(needle, bytes[index]) != wanted_at(needle, index)) return false;
    }
    return true;
}

static bool anywhere(const scan_needle *needle, const unsigned char *bytes, size_t len) {
    if (needle->len == 0u || needle->len > len) return false;
    for (size_t start = 0; start <= len - needle->len; start++) {
        if (here(needle, bytes + start)) return true;
    }
    return false;
}

static scan_needle base64_needle(const scan_key *key, size_t align) {
    size_t from = align * SCAN_BYTE_BITS;
    size_t until = (align + key->len) * SCAN_BYTE_BITS;
    scan_needle needle = {.key = key, .form = SCAN_BASE64, .align = align};
    needle.first = (from + SCAN_SEXTET_BITS - 1u) / SCAN_SEXTET_BITS;
    needle.len = until / SCAN_SEXTET_BITS - needle.first;
    return needle;
}

static bool encoded_holds(const scan_key *key, const unsigned char *bytes, size_t len) {
    for (size_t align = 0; align < SCAN_ALIGNMENTS; align++) {
        scan_needle needle = base64_needle(key, align);
        if (anywhere(&needle, bytes, len)) return true;
    }
    return false;
}

bool scan_holds(const scan_key *key, const unsigned char *bytes, size_t len) {
    if (key == NULL || bytes == NULL || key->len < SCAN_KEY_MIN || key->len > SCAN_KEY_MAX) return false;
    scan_needle plain = {.key = key, .len = key->len, .form = SCAN_PLAIN};
    scan_needle reversed = {.key = key, .len = key->len, .form = SCAN_REVERSED};
    scan_needle hex = {.key = key, .len = key->len * 2u, .form = SCAN_HEX};
    if (anywhere(&plain, bytes, len) || anywhere(&reversed, bytes, len)) return true;
    return anywhere(&hex, bytes, len) || encoded_holds(key, bytes, len);
}
