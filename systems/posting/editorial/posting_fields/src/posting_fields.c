#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

bool posting_fields_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes) {
    return core_hex_read(out, text, out_bytes) && !posting_values_all_zero(out, out_bytes);
}

void posting_fields_format_hex(const uint8_t *bytes, size_t len, char *out) {
    core_hex_write(out, bytes, len);
}

static bool valid_variant_char(unsigned char ch_byte) {
    bool lower = ch_byte >= 'a' && ch_byte <= 'z';
    bool digit = ch_byte >= '0' && ch_byte <= '9';
    return lower || digit || ch_byte == '-';
}

static bool copy_one_variant(const json_value_t *item, char slot[EDITORIAL_IMAGE_NAME_BYTES], uint8_t *out_reason) {
    core_str_t name = {NULL, 0};
    if (!json_get_str(item, &name) || name.len == 0 || name.len > EDITORIAL_IMAGE_NAME_BYTES) {
        *out_reason = POSTING_REASON_BAD_RULE;
        return false;
    }
    for (size_t idx = 0; idx < name.len; idx++) {
        if (!valid_variant_char((unsigned char)name.ptr[idx])) {
            *out_reason = POSTING_REASON_BAD_RULE;
            return false;
        }
    }
    memcpy(slot, name.ptr, name.len);
    return true;
}

bool posting_fields_parse_images(const json_value_t *array, char out_images[EDITORIAL_IMAGES_BYTES],
                                 uint8_t *out_count, uint8_t *out_reason) {
    size_t count;
    memset(out_images, 0, EDITORIAL_IMAGES_BYTES);
    *out_count = 0;
    if (json_type(array) != JSON_ARRAY) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    count = json_len(array);
    if (count > EDITORIAL_IMAGES_MAX) {
        *out_reason = POSTING_REASON_TOO_MANY_IMAGES;
        return false;
    }
    for (size_t idx = 0; idx < count; idx++) {
        if (!copy_one_variant(json_at(array, idx), out_images + idx * EDITORIAL_IMAGE_NAME_BYTES, out_reason)) {
            return false;
        }
    }
    return core_narrow_u8(count, out_count);
}
