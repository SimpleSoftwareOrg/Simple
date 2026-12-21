#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/deskcrop/src/deskcrop_internal.h"

bool deskcrop_fail(deskcrop_error *error, const char *message) {
    size_t length;
    if (error == NULL) {
        return false;
    }
    length = strlen(message);
    if (length >= sizeof error->text) {
        length = sizeof error->text - 1u;
    }
    memcpy(error->text, message, length);
    error->text[length] = '\0';
    error->set = true;
    return false;
}

bool deskcrop_fail_with(deskcrop_error *error, const char *prefix, const char *value) {
    core_buf_t buffer;
    if (error == NULL) {
        return false;
    }
    if (!core_buf_init(&buffer, error->text, sizeof error->text)) {
        error->text[0] = '\0';
        error->set = true;
        return false;
    }
    core_buf_put_str(&buffer, core_str_from_cstr(prefix));
    core_buf_put_str(&buffer, core_str_from_cstr(value));
    if (core_buf_overflow(&buffer)) {
        return deskcrop_fail(error, "argument text is too long");
    }
    error->set = true;
    return false;
}

static bool deskcrop_lower_byte(unsigned char byte) {
    return byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
}

static bool deskcrop_digit_byte(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

bool deskcrop_name_valid(core_str_t name) {
    unsigned char first;
    if (name.ptr == NULL) return false;
    if (name.len < DESKCROP_NAME_MIN || name.len > DESKCROP_NAME_MAX) return false;
    first = (unsigned char)name.ptr[0];
    if (!deskcrop_lower_byte(first)) return false;
    for (size_t index = 1u; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (!deskcrop_lower_byte(byte) && !deskcrop_digit_byte(byte) &&
            byte != (unsigned char)'_') {
            return false;
        }
    }
    return true;
}

static bool deskcrop_decimal_digit(unsigned char byte, uint32_t *out) {
    if (byte < (unsigned char)'0' || byte > (unsigned char)'9') return false;
    *out = (uint32_t)(byte - (unsigned char)'0');
    return true;
}

static bool deskcrop_decimal_add(uint32_t *value, uint32_t digit, uint32_t limit) {
    if (digit > limit) return false;
    if (*value > (limit - digit) / 10u) return false;
    *value = *value * 10u + digit;
    return true;
}

static bool deskcrop_parse_decimal(core_str_t text, uint32_t limit, uint32_t *out) {
    uint32_t value = 0u;
    if (text.ptr == NULL || out == NULL) return false;
    if (text.len == 0u) return false;
    if (text.len > 1u && text.ptr[0] == '0') return false;
    for (size_t index = 0u; index < text.len; index++) {
        uint32_t digit = 0u;
        if (!deskcrop_decimal_digit((unsigned char)text.ptr[index], &digit)) return false;
        if (!deskcrop_decimal_add(&value, digit, limit)) return false;
    }
    *out = value;
    return true;
}

static bool deskcrop_take_rect_part(core_str_t *rest, core_str_t *part) {
    size_t length = 0u;
    if (rest->ptr == NULL || rest->len == 0u) {
        return false;
    }
    while (length < rest->len && rest->ptr[length] != ',') {
        length += 1u;
    }
    part->ptr = rest->ptr;
    part->len = length;
    if (length == rest->len) {
        rest->ptr = NULL;
        rest->len = 0u;
        return true;
    }
    rest->ptr += length + 1u;
    rest->len -= length + 1u;
    return rest->len > 0u;
}

static bool deskcrop_rect_fits(const uint32_t values[4]) {
    if (values[2] == 0u || values[3] == 0u) {
        return false;
    }
    if (values[0] > (uint32_t)DESKCROP_FRAME_WIDTH - values[2]) {
        return false;
    }
    return values[1] <= (uint32_t)DESKCROP_FRAME_HEIGHT - values[3];
}

static bool deskcrop_rect_read_part(core_str_t *rest, uint32_t index, uint32_t *out_value) {
    core_str_t part = {NULL, 0u};
    uint32_t limit = (uint32_t)DESKCROP_FRAME_HEIGHT;
    if (index == 0u || index == 2u) {
        limit = (uint32_t)DESKCROP_FRAME_WIDTH;
    }
    if (!deskcrop_take_rect_part(rest, &part)) return false;
    return deskcrop_parse_decimal(part, limit, out_value);
}

bool deskcrop_rect_parse(core_str_t text, deskcrop_rect *out) {
    core_str_t rest = text;
    uint32_t values[4] = {0u, 0u, 0u, 0u};
    for (uint32_t index = 0u; index < 4u; index++) {
        if (!deskcrop_rect_read_part(&rest, index, &values[index])) return false;
    }
    if (rest.len != 0u || out == NULL || !deskcrop_rect_fits(values)) return false;
    out->left = values[0];
    out->top = values[1];
    out->width = values[2];
    out->height = values[3];
    return true;
}

bool deskcrop_tolerance_parse(core_str_t text, uint32_t *out) {
    return deskcrop_parse_decimal(text, (uint32_t)DESKCROP_TOL_MAX, out);
}

bool deskcrop_delta_parse(core_str_t text, uint32_t *out) {
    return deskcrop_parse_decimal(text, (uint32_t)DESKCROP_DELTA_MAX, out);
}

void deskcrop_hex_lower(const uint8_t *digest, char out[DESKCROP_HASH_HEX_BYTES + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < (size_t)PIXCHECK_DIGEST_BYTES; index++) {
        uint32_t value = digest[index];
        out[index * 2u] = digits[(value >> 4u) & 0x0fu];
        out[index * 2u + 1u] = digits[value & 0x0fu];
    }
    out[DESKCROP_HASH_HEX_BYTES] = '\0';
}
