#include "tools/postshadow/src/postshadow_internal.h"

static const char *const postshadow_channel_names[EDITORIAL_CHANNELS_MAX] = {
    "telegram",
    "viber",
    "google_business",
    "facebook",
    "instagram",
    "manual",
    "desk",
    "channel_8",
    "channel_9",
    "channel_10",
    "channel_11",
    "channel_12",
    "channel_13",
    "channel_14",
    "channel_15",
    "channel_16",
};

bool postshadow_channel_from_name(core_str_t name, uint8_t *out_channel) {
    if (out_channel == NULL || name.ptr == NULL || name.len == 0) return false;
    for (uint8_t index = 0; index < EDITORIAL_CHANNELS_MAX; index++) {
        core_str_t candidate = core_str_from_cstr(postshadow_channel_names[index]);
        if (core_str_eq(name, candidate)) {
            *out_channel = (uint8_t)(index + 1u);
            return true;
        }
    }
    return false;
}

const char *postshadow_channel_name(uint8_t channel) {
    if (channel < 1 || channel > EDITORIAL_CHANNELS_MAX) return "unknown";
    return postshadow_channel_names[channel - 1u];
}

bool postshadow_u16_from_size(size_t value, uint16_t *out) {
    if (out == NULL || value > UINT16_MAX) return false;
    *out = 0;
    *out = (uint16_t)value;
    return true;
}

bool postshadow_u32_from_size(size_t value, uint32_t *out) {
    if (out == NULL || value > UINT32_MAX) return false;
    *out = 0;
    *out = (uint32_t)value;
    return true;
}

bool postshadow_is_zero_bytes(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return count == 0;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

void postshadow_hex_lower(const uint8_t bytes[EDITORIAL_ID_BYTES], char out[EDITORIAL_ID_BYTES * 2]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        uint8_t value = bytes[index];
        out[index * 2] = digits[(value >> 4) & 0x0fu];
        out[index * 2 + 1] = digits[value & 0x0fu];
    }
}
