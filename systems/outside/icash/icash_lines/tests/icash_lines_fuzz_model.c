#include <stdlib.h>
#include <string.h>

#include "systems/outside/icash/icash_lines/tests/icash_lines_fuzz.h"

enum { NUMBER_DIGITS = 20, PRODUCT_DIGITS = 44, SAFE_DIGITS = 17 };

static const char digit_text[] = "0123456789";
static const uint8_t digit_values[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
static const uint64_t powers[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000};

typedef struct digit_number {
    uint8_t digits[PRODUCT_DIGITS];
} digit_number;

void icash_lines_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint8_t icash_lines_fuzz_byte(fuzz_source *source) {
    uint8_t value = 0;
    if (source->offset < source->size) {
        value = source->data[source->offset];
        source->offset++;
    }
    return value;
}

bool fuzz_to_i32(int64_t value, int32_t *out) {
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    int32_t built = 0;
    if (magnitude > INT32_MAX) return false;
    for (int32_t bit = 30; bit >= 0; bit--) built = built * 2 + (((magnitude >> bit) & 1u) != 0 ? 1 : 0);
    *out = value < 0 ? -built : built;
    return true;
}

uint8_t fuzz_below(fuzz_source *source, uint8_t bound) {
    uint8_t value = icash_lines_fuzz_byte(source);
    if (bound == 0) return 0;
    while (value >= bound) value -= bound;
    return value;
}

void fuzz_put(fuzz_doc *doc, const char *text) {
    for (const char *cursor = text; *cursor != 0 && doc->bytes < FUZZ_BODY_ROOM; cursor++) {
        doc->body[doc->bytes] = (unsigned char)*cursor;
        doc->bytes++;
    }
}

static void put_digits(fuzz_doc *doc, uint64_t value, uint8_t least) {
    char text[NUMBER_DIGITS + 1];
    uint32_t used = 0;
    while ((value > 0 || used < least || used == 0) && used < NUMBER_DIGITS) {
        text[NUMBER_DIGITS - 1u - used] = digit_text[value % 10u];
        value /= 10u;
        used++;
    }
    text[NUMBER_DIGITS] = 0;
    fuzz_put(doc, text + NUMBER_DIGITS - used);
}

void fuzz_put_decimal(fuzz_doc *doc, const fuzz_decimal *decimal, bool quoted) {
    if (quoted) fuzz_put(doc, "\"");
    if (decimal->negative) fuzz_put(doc, "-");
    put_digits(doc, decimal->whole, 1);
    if (decimal->places > 0) {
        fuzz_put(doc, ".");
        put_digits(doc, decimal->fraction, decimal->places);
    }
    if (quoted) fuzz_put(doc, "\"");
}

void fuzz_put_number(fuzz_doc *doc, uint64_t value) {
    put_digits(doc, value, 1);
}

static uint64_t scaled_of(const fuzz_decimal *decimal) {
    return decimal->whole * powers[decimal->places] + decimal->fraction;
}

int64_t fuzz_model_round(const fuzz_decimal *decimal, uint32_t scale_places) {
    uint64_t scaled = scaled_of(decimal), units, divisor;
    if (scale_places >= decimal->places) {
        units = scaled * powers[scale_places - decimal->places];
    } else {
        divisor = powers[decimal->places - scale_places];
        units = scaled / divisor + ((scaled % divisor) * 2u >= divisor ? 1u : 0u);
    }
    return decimal->negative ? -(int64_t)units : (int64_t)units;
}

static void digits_of(uint64_t value, digit_number *number) {
    memset(number, 0, sizeof *number);
    for (uint32_t place = 0; place < NUMBER_DIGITS && value > 0; place++) {
        number->digits[place] = digit_values[value % 10u];
        value /= 10u;
    }
}

static void multiply(const digit_number *left, const digit_number *right, digit_number *product) {
    uint32_t carry;
    memset(product, 0, sizeof *product);
    for (uint32_t outer = 0; outer < NUMBER_DIGITS; outer++) {
        carry = 0;
        for (uint32_t inner = 0; inner + outer < PRODUCT_DIGITS; inner++) {
            uint32_t place = inner + outer;
            uint32_t sum = product->digits[place] + carry + (inner < NUMBER_DIGITS ? left->digits[outer] * right->digits[inner] : 0u);
            product->digits[place] = digit_values[sum % 10u];
            carry = sum / 10u;
        }
    }
}

static bool rounded_integer(const digit_number *product, int32_t point, uint64_t *value) {
    uint64_t integer = 0;
    int32_t top = PRODUCT_DIGITS - 1;
    while (top >= 0 && product->digits[top] == 0) top--;
    if (top - point >= SAFE_DIGITS) return false;
    for (int32_t place = top; place >= point && place >= 0; place--) integer = integer * 10u + product->digits[place];
    for (int32_t shift = point; shift < 0; shift++) integer *= 10u;
    if (point > 0 && product->digits[point - 1] >= 5) integer++;
    *value = integer;
    return true;
}

bool fuzz_model_line_cents(const fuzz_decimal *quantity, const fuzz_decimal *price, int64_t *cents) {
    digit_number left, right, product;
    uint64_t magnitude;
    int32_t point = (int32_t)quantity->places + (int32_t)price->places - 2;
    digits_of(scaled_of(quantity), &left);
    digits_of(scaled_of(price), &right);
    multiply(&left, &right, &product);
    if (!rounded_integer(&product, point, &magnitude)) return false;
    *cents = quantity->negative != price->negative ? -(int64_t)magnitude : (int64_t)magnitude;
    return true;
}
