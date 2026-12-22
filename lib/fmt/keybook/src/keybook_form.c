#include "lib/fmt/keybook/keybook.h"

enum {
    KEYBOOK_BYTE_LOW = 0x21,
    KEYBOOK_BYTE_HIGH = 0x7E,
    KEYBOOK_BOT_DIGITS_MIN = 6,
    KEYBOOK_BOT_DIGITS_MAX = 12,
    KEYBOOK_BOT_TAIL_MIN = 30,
    KEYBOOK_BOT_TAIL_MAX = 64,
    KEYBOOK_NUMBER_MAX = 32,
    KEYBOOK_LONG_MIN = 16,
    KEYBOOK_SHORT_MIN = 12,
    KEYBOOK_SHORT_MAX = 256
};

typedef bool (*keybook_byte_test)(unsigned char byte);

static bool keybook_digit(unsigned char byte) { return byte >= '0' && byte <= '9'; }

static bool keybook_word_byte(unsigned char byte) {
    return keybook_digit(byte) || (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_' || byte == '-';
}

static bool keybook_visible(unsigned char byte) { return byte >= KEYBOOK_BYTE_LOW && byte <= KEYBOOK_BYTE_HIGH; }

static bool keybook_all(core_str_t text, keybook_byte_test accepts) {
    for (size_t index = 0; index < text.len; index++) {
        if (!accepts((unsigned char)text.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool keybook_within(size_t len, size_t least, size_t most) { return len >= least && len <= most; }

static bool keybook_bot_token(core_str_t value) {
    size_t colon = 0;
    while (colon < value.len && value.ptr[colon] != ':') {
        colon++;
    }
    if (colon == value.len) {
        return false;
    }
    core_str_t digits = {value.ptr, colon};
    core_str_t tail = {value.ptr + colon + 1u, value.len - colon - 1u};
    return keybook_within(digits.len, KEYBOOK_BOT_DIGITS_MIN, KEYBOOK_BOT_DIGITS_MAX) && keybook_all(digits, keybook_digit) &&
           keybook_within(tail.len, KEYBOOK_BOT_TAIL_MIN, KEYBOOK_BOT_TAIL_MAX) && keybook_all(tail, keybook_word_byte);
}

static bool keybook_readable(core_str_t value) {
    return value.ptr != NULL && value.len > 0 && value.len <= KEYBOOK_VALUE_MAX && keybook_all(value, keybook_visible);
}

bool keybook_form_ok(const keybook_rule *rule, core_str_t value) {
    if (rule == NULL || !keybook_readable(value)) {
        return false;
    }
    switch (rule->form) {
    case KEYBOOK_FORM_BOT_TOKEN:
        return keybook_bot_token(value);
    case KEYBOOK_FORM_NUMBER:
        return value.len <= KEYBOOK_NUMBER_MAX && keybook_all(value, keybook_digit);
    case KEYBOOK_FORM_LONG_KEY:
        return value.len >= KEYBOOK_LONG_MIN;
    case KEYBOOK_FORM_SHORT_SECRET:
        return keybook_within(value.len, KEYBOOK_SHORT_MIN, KEYBOOK_SHORT_MAX);
    default:
        return false;
    }
}
