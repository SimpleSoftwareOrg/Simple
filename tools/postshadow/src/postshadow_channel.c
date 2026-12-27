#include <string.h>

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

uint64_t postshadow_mix_hash(uint64_t value) {
    uint64_t mixed = value;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}

uint64_t postshadow_hash_bytes(uint64_t seed, const void *bytes, size_t length) {
    const unsigned char *cursor = bytes;
    uint64_t hash = seed == 0 ? 14695981039346656037ULL : seed;
    for (size_t index = 0; index < length; index++) {
        hash ^= (uint64_t)cursor[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

uint8_t postshadow_channel_map_target(const postshadow_channel_map *map, uint8_t log_channel) {
    uint8_t slot;
    if (log_channel < 1u || log_channel > EDITORIAL_CHANNELS_MAX) return 0;
    if (map == NULL) return log_channel;
    slot = (uint8_t)(log_channel - 1u);
    if (map->explicit_log[slot] != 0) return map->export_of_log[slot];
    if (map->log_of_export[slot] != 0) return 0;
    return log_channel;
}

uint8_t postshadow_channel_map_display(const postshadow_channel_map *map, uint8_t export_channel) {
    uint8_t slot;
    if (export_channel < 1u || export_channel > EDITORIAL_CHANNELS_MAX) return 0;
    if (map == NULL) return export_channel;
    slot = (uint8_t)(export_channel - 1u);
    if (map->log_of_export[slot] != 0) return map->log_of_export[slot];
    return export_channel;
}

static void postshadow_copy_capped(char *out, size_t cap, const char *text, size_t length) {
    size_t copy = length < cap - 1u ? length : cap - 1u;
    if (copy > 0) memcpy(out, text, copy);
    out[copy] = '\0';
}

static uint8_t postshadow_mapped_exp(const postshadow_channel_map *map, uint8_t log_channel) {
    if (map == NULL || log_channel < 1u || log_channel > EDITORIAL_CHANNELS_MAX) return 0;
    if (map->explicit_log[log_channel - 1u] == 0) return 0;
    return map->export_of_log[log_channel - 1u];
}

static void postshadow_write_arrow_label(char *out, size_t cap, const char *left, const char *right) {
    size_t left_len = strlen(left);
    size_t right_len = strlen(right);
    if (left_len + 2u + right_len >= cap) {
        postshadow_copy_capped(out, cap, left, left_len);
        return;
    }
    memcpy(out, left, left_len);
    memcpy(out + left_len, "->", 2u);
    memcpy(out + left_len + 2u, right, right_len);
    out[left_len + 2u + right_len] = '\0';
}

void postshadow_format_channel_label(const postshadow_channel_map *map, uint8_t log_channel, char *out, size_t cap) {
    const char *left = postshadow_channel_name(log_channel);
    uint8_t exp_channel = postshadow_mapped_exp(map, log_channel);
    if (cap == 0) return;
    if (exp_channel == 0 || exp_channel == log_channel) {
        postshadow_copy_capped(out, cap, left, strlen(left));
        return;
    }
    postshadow_write_arrow_label(out, cap, left, postshadow_channel_name(exp_channel));
}
