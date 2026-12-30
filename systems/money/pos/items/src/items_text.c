#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/pos/items/src/items_part.h"

enum { ASCII_CASE_GAP = 0x20, CLUB_PREFIX_BYTES = 5, DECIMAL_DIGITS = 10 };

enum {
    CYRILLIC_CAPITAL_LEAD = 0xD0,
    CYRILLIC_SMALL_LEAD = 0xD1,
    CYRILLIC_CAPITAL_A = 0x90,
    CYRILLIC_CAPITAL_ER = 0xA0,
    CYRILLIC_SMALL_A = 0xB0,
    CYRILLIC_CASE_GAP = 0x20,
    CYRILLIC_IO_CASE_GAP = 0x10
};

static const char items_nothing[] = "";

static bool utf8_ok(const uint8_t *bytes, size_t count) {
    size_t position = 0;
    while (position < count) {
        size_t length = json_utf8_seq_len(bytes + position, count - position);
        if (length == 0) return false;
        position += length;
    }
    return true;
}

static size_t text_length(const char *text, size_t bytes) {
    const char *nul = memchr(text, 0, bytes);
    return nul == NULL ? bytes : (size_t)(nul - text);
}

bool items_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

bool items_text_ok(const char *text, size_t bytes) {
    if (text == NULL) return false;
    size_t length = text_length(text, bytes);
    return items_all_zero(text + length, bytes - length) && utf8_ok((const uint8_t *)text, length);
}

core_str_t items_text(const char *text, size_t bytes) {
    core_str_t view = {text, text_length(text, bytes)};
    return view;
}

core_str_t items_empty_text(void) {
    core_str_t view = {items_nothing, 0};
    return view;
}

static unsigned char ascii_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (byte + ASCII_CASE_GAP) & UINT8_MAX : byte;
}

static size_t fold_at(char *text, size_t bytes, size_t position) {
    unsigned char *letter = (unsigned char *)text + position;
    unsigned char lead = letter[0], next;
    if (lead != CYRILLIC_CAPITAL_LEAD || position + 1u >= bytes) {
        letter[0] = ascii_lower(lead);
        return 1;
    }
    next = letter[1];
    if (next >= UTF8_CONTINUATION && next < CYRILLIC_CAPITAL_A) {
        letter[0] = CYRILLIC_SMALL_LEAD;
        letter[1] = (next + CYRILLIC_IO_CASE_GAP) & UINT8_MAX;
    } else if (next >= CYRILLIC_CAPITAL_A && next < CYRILLIC_CAPITAL_ER) {
        letter[1] = (next + CYRILLIC_CASE_GAP) & UINT8_MAX;
    } else if (next >= CYRILLIC_CAPITAL_ER && next < CYRILLIC_SMALL_A) {
        letter[0] = CYRILLIC_SMALL_LEAD;
        letter[1] = (next - CYRILLIC_CASE_GAP) & UINT8_MAX;
    }
    return UTF8_MULTIBYTE_MIN_LENGTH;
}

static core_str_t folded_copy(core_str_t text, char *buffer) {
    core_str_t view = {buffer, text.len};
    size_t position = 0;
    if (text.len > 0) memcpy(buffer, text.ptr, text.len);
    while (position < text.len) position += fold_at(buffer, text.len, position);
    return view;
}

bool items_fold_equal(core_str_t left, core_str_t right) {
    char left_folded[POS_NAME_BYTES], right_folded[POS_NAME_BYTES];
    if (left.len != right.len || left.len > POS_NAME_BYTES) return false;
    return core_str_eq(folded_copy(left, left_folded), folded_copy(right, right_folded));
}

bool items_fold_contains(core_str_t hay, core_str_t needle) {
    char hay_folded[POS_NAME_BYTES], needle_folded[POS_NAME_BYTES];
    if (hay.len > POS_NAME_BYTES || needle.len > hay.len) return false;
    return core_str_find(folded_copy(hay, hay_folded), folded_copy(needle, needle_folded)) != CORE_NPOS;
}

bool items_inv_equal(const char *left, const char *right) {
    for (size_t index = 0; index < POS_INV_BYTES; index++) {
        if (ascii_lower((unsigned char)left[index]) != ascii_lower((unsigned char)right[index])) return false;
    }
    return true;
}

void items_club_inv(uint32_t key, char *inv) {
    char digits[DECIMAL_DIGITS];
    size_t count = 0;
    memset(inv, 0, POS_INV_BYTES);
    memcpy(inv, "CLUB-", CLUB_PREFIX_BYTES);
    do {
        digits[count] = '0' + key % CORE_DECIMAL_BASE;
        count++;
        key /= CORE_DECIMAL_BASE;
    } while (key != 0);
    for (size_t index = 0; index < count; index++) inv[CLUB_PREFIX_BYTES + index] = digits[count - 1u - index];
}

int32_t items_text_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}
