#include <stdbool.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_DIGITS_MAX = 20, ROWS_DECIMAL = 10 };

static uint32_t rows_put_digits(char *shown, uint32_t length, uint64_t value) {
    char reversed[ROWS_DIGITS_MAX];
    uint32_t count = 0;
    uint64_t rest = value;
    do {
        reversed[count] = '0' + rest % ROWS_DECIMAL;
        count++;
        rest /= ROWS_DECIMAL;
    } while (rest > 0);
    while (count > 0) {
        count--;
        shown[length] = reversed[count];
        length++;
    }
    return length;
}

uint32_t rows_number_text(uint8_t tag, uint64_t raw, char shown[ROWS_NUMBER_TEXT_BYTES]) {
    bool negative = tag != ROWS_TAG_UNSIGNED && (raw >> ROWS_SIGN_BIT) != 0;
    uint64_t magnitude = negative ? 0u - raw : raw;
    uint32_t length = 0;
    if (negative) {
        shown[length] = '-';
        length++;
    }
    if (tag != ROWS_TAG_CENTS) return rows_put_digits(shown, length, magnitude);
    length = rows_put_digits(shown, length, magnitude / ROWS_CENTS_PER_UNIT);
    shown[length] = '.';
    length++;
    shown[length] = '0' + magnitude % ROWS_CENTS_PER_UNIT / ROWS_DECIMAL;
    length++;
    shown[length] = '0' + magnitude % ROWS_DECIMAL;
    length++;
    return length;
}

unsigned char rows_spaced_byte(unsigned char byte) {
    return byte < ROWS_FIRST_PRINTABLE ? (unsigned char)' ' : byte;
}

bool rows_mask_known(uint8_t rule) {
    return rule == ROWS_MASK_SPACE || rule == ROWS_MASK_QUESTION;
}

unsigned char rows_mask_byte(uint8_t rule, unsigned char byte) {
    bool control = byte < ROWS_FIRST_PRINTABLE || byte == ROWS_DELETE_BYTE;
    if (!control) return byte;
    return rule == ROWS_MASK_QUESTION ? (unsigned char)'?' : (unsigned char)' ';
}
