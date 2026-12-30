#include "lib/view/words/words.h"

#include <stdbool.h>

#include "lib/base/core/hex.h"

enum { UUID_TIME_MIDDLE_AT = 4, UUID_VERSION_AT = 6, UUID_VARIANT_AT = 8, UUID_NODE_AT = 10 };

static bool words_dashed_before(size_t index) {
    return index == UUID_TIME_MIDDLE_AT || index == UUID_VERSION_AT || index == UUID_VARIANT_AT || index == UUID_NODE_AT;
}

size_t words_uuid_text(const uint8_t identity[WORDS_IDENTITY_BYTES], char *place, size_t capacity) {
    size_t length = 0;
    if (identity == NULL || place == NULL || capacity < WORDS_UUID_BYTES) return 0;
    for (size_t index = 0; index < WORDS_IDENTITY_BYTES; index++) {
        if (words_dashed_before(index)) {
            place[length] = '-';
            length++;
        }
        core_hex_write(place + length, &identity[index], 1);
        length += CORE_HEX_SIGNS_OF_BYTE;
    }
    return length;
}

void words_put_uuid(rows *builder, uint8_t key, const uint8_t identity[WORDS_IDENTITY_BYTES]) {
    char shown[WORDS_UUID_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_uuid_text(identity, shown, sizeof shown)});
}
