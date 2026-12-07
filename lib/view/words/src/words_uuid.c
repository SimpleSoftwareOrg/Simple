#include "lib/view/words/words.h"

#include <stdbool.h>

enum {
    UUID_FIRST_DASH_BYTE = 4,
    UUID_SECOND_DASH_BYTE = 6,
    UUID_THIRD_DASH_BYTE = 8,
    UUID_FOURTH_DASH_BYTE = 10,
    NIBBLE_BITS = 4,
    NIBBLE_MASK = 15
};

static const char words_hex[] = "0123456789abcdef";

static bool words_dashed_before(size_t index) {
    return index == UUID_FIRST_DASH_BYTE || index == UUID_SECOND_DASH_BYTE || index == UUID_THIRD_DASH_BYTE ||
           index == UUID_FOURTH_DASH_BYTE;
}

size_t words_uuid_text(const uint8_t identity[WORDS_IDENTITY_BYTES], char *place, size_t capacity) {
    size_t length = 0;
    if (identity == NULL || place == NULL || capacity < WORDS_UUID_BYTES) return 0;
    for (size_t index = 0; index < WORDS_IDENTITY_BYTES; index++) {
        if (words_dashed_before(index)) place[length++] = '-';
        place[length++] = words_hex[identity[index] >> NIBBLE_BITS];
        place[length++] = words_hex[identity[index] & NIBBLE_MASK];
    }
    return length;
}

void words_put_uuid(rows *builder, uint8_t key, const uint8_t identity[WORDS_IDENTITY_BYTES]) {
    char shown[WORDS_UUID_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_uuid_text(identity, shown, sizeof shown)});
}
