#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/scan/scan.h"
#include "lib/base/core/hex.h"

enum { SCAN_BYTE_BITS = 8, SCAN_SEXTET_BITS = 6, SCAN_SEXTET_MASK = 63, SCAN_ALIGNMENTS = 3 };

enum { SCAN_NIBBLE_BITS = 4, SCAN_NIBBLE_MASK = 15, SCAN_SMALL_BIT = 'a' - 'A' };

enum { SCAN_ALIGNMENT_BITS = SCAN_BYTE_BITS - SCAN_SEXTET_BITS };

typedef enum { SCAN_PLAIN = 0, SCAN_REVERSED, SCAN_HEX, SCAN_BASE64 } scan_form;

typedef struct scan_needle {
    const scan_key *key;
    size_t len;
    size_t stretch;
    size_t first;
    size_t align;
    scan_form form;
} scan_needle;

typedef struct scan_place {
    const unsigned char *bytes;
    size_t len;
    size_t spot;
    bool marks;
} scan_place;

static const size_t scan_stretches[] = {
    [SCAN_PLAIN] = SCAN_STRETCH,
    [SCAN_REVERSED] = SCAN_STRETCH,
    [SCAN_HEX] = SCAN_STRETCH * CORE_HEX_SIGNS_OF_BYTE,
    [SCAN_BASE64] = (SCAN_STRETCH * SCAN_BYTE_BITS - (SCAN_SEXTET_BITS - SCAN_ALIGNMENT_BITS)) / SCAN_SEXTET_BITS,
};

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
    unsigned char byte = key->bytes[index / CORE_HEX_SIGNS_OF_BYTE];
    return (unsigned char)scan_hex_digits[index % CORE_HEX_SIGNS_OF_BYTE == 0u ? byte >> SCAN_NIBBLE_BITS : byte & SCAN_NIBBLE_MASK];
}

static unsigned char seen_as(const scan_needle *needle, unsigned char byte) {
    if (needle->form == SCAN_HEX && byte >= 'A' && byte <= 'F') return byte | SCAN_SMALL_BIT;
    if (needle->form != SCAN_BASE64) return byte;
    if (byte == '-') return '+';
    return byte == '_' ? '/' : byte;
}

static bool left_out(const scan_place *place, size_t spot) {
    unsigned char byte = place->bytes[spot];
    if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n') return true;
    return place->marks && spot > 0u && place->bytes[spot - 1u] == '\n' && (byte == '+' || byte == '-');
}

static size_t before(const scan_needle *needle, const scan_place *place, size_t index) {
    size_t run = 0;
    for (size_t spot = place->spot; spot > 0u && run < index && run < needle->stretch; spot--) {
        if (left_out(place, spot - 1u)) continue;
        if (seen_as(needle, place->bytes[spot - 1u]) != wanted_at(needle, index - run - 1u)) break;
        run++;
    }
    return run;
}

static size_t after(const scan_needle *needle, const scan_place *place, size_t index) {
    size_t run = 0;
    for (size_t spot = place->spot; spot < place->len && run < needle->len - index && run < needle->stretch; spot++) {
        if (left_out(place, spot)) continue;
        if (seen_as(needle, place->bytes[spot]) != wanted_at(needle, index + run)) break;
        run++;
    }
    return run;
}

static bool across(const scan_needle *needle, const scan_place *place) {
    for (size_t index = 0; index < needle->len; index++) {
        size_t run = after(needle, place, index);
        if (run > 0u && run + before(needle, place, index) >= needle->stretch) return true;
    }
    return false;
}

static bool walk(const scan_needle *needle, scan_place place) {
    size_t kept = 0;
    for (; place.spot < place.len; place.spot++) {
        if (left_out(&place, place.spot)) continue;
        kept++;
        if (kept % needle->stretch == 0u && across(needle, &place)) return true;
    }
    return false;
}

static bool anywhere(scan_needle needle, const unsigned char *bytes, size_t len) {
    scan_place place = {.bytes = bytes, .len = len};
    size_t most = scan_stretches[needle.form];
    if (needle.len == 0u) return false;
    needle.stretch = needle.len < most ? needle.len : most;
    if (walk(&needle, place)) return true;
    place.marks = true;
    return walk(&needle, place);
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
        if (anywhere(base64_needle(key, align), bytes, len)) return true;
    }
    return false;
}

bool scan_holds(const scan_key *key, const unsigned char *bytes, size_t len) {
    if (key == NULL || bytes == NULL || key->len < SCAN_KEY_MIN || key->len > SCAN_KEY_MAX) return false;
    scan_needle plain = {.key = key, .len = key->len, .form = SCAN_PLAIN};
    scan_needle reversed = {.key = key, .len = key->len, .form = SCAN_REVERSED};
    scan_needle hex = {.key = key, .len = key->len * CORE_HEX_SIGNS_OF_BYTE, .form = SCAN_HEX};
    if (anywhere(plain, bytes, len) || anywhere(reversed, bytes, len)) return true;
    return anywhere(hex, bytes, len) || encoded_holds(key, bytes, len);
}
