#include "lib/drv/rootload/rootorder.h"

#include <string.h>

#include "lib/base/core/parse.h"

enum { HEX_LETTERS_AT = 10 };

static bool take_word(core_str_t *rest, const char *word) {
    core_str_t wanted = core_str_from_cstr(word);
    if (!core_str_starts_with(*rest, wanted)) return false;
    *rest = (core_str_t){rest->ptr + wanted.len, rest->len - wanted.len};
    return true;
}

static bool take_line(core_str_t *rest, core_str_t *line) {
    size_t end = 0;
    while (end < rest->len && rest->ptr[end] != '\n') end++;
    if (end == rest->len) return false;
    *line = (core_str_t){rest->ptr, end};
    *rest = (core_str_t){rest->ptr + end + 1u, rest->len - end - 1u};
    return true;
}

static bool number_of(core_str_t digits, uint64_t *number) {
    return digits.len > 0 && digits.ptr[0] != '0' && core_parse_u64(digits, number);
}

static bool nibble_of(char digit, uint8_t *nibble) {
    if (digit >= '0' && digit <= '9') {
        *nibble = (uint8_t)(digit - '0');
        return true;
    }
    if (digit < 'a' || digit > 'f') return false;
    *nibble = (uint8_t)(digit - 'a' + HEX_LETTERS_AT);
    return true;
}

static bool digest_of(core_str_t hex, rootorder *order) {
    if (hex.len != ROOTORDER_HEX_BYTES) return false;
    for (size_t index = 0; index < ROOTORDER_DIGEST_BYTES; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        if (!nibble_of(hex.ptr[index * 2u], &high) || !nibble_of(hex.ptr[index * 2u + 1u], &low)) return false;
        order->digest[index] = (uint8_t)(high << 4u | low);
    }
    memcpy(order->name, hex.ptr, ROOTORDER_HEX_BYTES);
    memcpy(order->name + ROOTORDER_HEX_BYTES, ".so", sizeof ".so");
    return true;
}

bool rootorder_read(core_str_t text, rootorder *order) {
    core_str_t line;
    memset(order, 0, sizeof *order);
    if (text.ptr == NULL || !take_word(&text, "order 1\nnumber ") || !take_line(&text, &line)) return false;
    if (!number_of(line, &order->number) || !take_word(&text, "digest ") || !take_line(&text, &line)) return false;
    return text.len == 0 && digest_of(line, order);
}
