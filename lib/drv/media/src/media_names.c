#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"
#include "mbedtls/sha256.h"

enum {
    SHA256_NOT_224 = 0,
    NIBBLE_BITS = 4,
    NIBBLE_MASK = 15,
    BYTE_MASK = 255,
    HEX_BASE = 16,
    BYTE_DIGITS = 2,
    UPLOAD_DIGITS = 8,
    PART_DIGITS = 2,
    UPLOAD_AT = 5,
    DASH_AT = 13,
    PART_AT = 14
};

static const char HEX_DIGITS[] = "0123456789abcdef";
static const char STAGING_PREFIX[] = "part-";
static const unsigned char NOTHING[1] = {0};

bool media_hash(const unsigned char *bytes, size_t len, unsigned char *hash) {
    const unsigned char *input = len == 0 ? NOTHING : bytes;
    if (input == NULL || hash == NULL) return false;
    return mbedtls_sha256(input, len, hash, SHA256_NOT_224) == 0;
}

static void put_hex(char *into, uint32_t value, uint32_t digits) {
    for (uint32_t index = 0; index < digits; index++) {
        uint32_t shift = (digits - 1u - index) * NIBBLE_BITS;
        into[index] = HEX_DIGITS[(value >> shift) & NIBBLE_MASK];
    }
}

core_str_t media_final_name(media_name *name, const unsigned char *hash) {
    for (uint32_t index = 0; index < MEDIA_HASH_BYTES; index++) put_hex(&name->text[BYTE_DIGITS * index], hash[index], BYTE_DIGITS);
    name->text[MEDIA_FINAL_NAME_BYTES] = '\0';
    return (core_str_t){.ptr = name->text, .len = MEDIA_FINAL_NAME_BYTES};
}

core_str_t media_staging_name(media_name *name, uint32_t upload, uint32_t part) {
    memcpy(name->text, STAGING_PREFIX, MEDIA_STAGING_PREFIX_BYTES);
    put_hex(&name->text[UPLOAD_AT], upload, UPLOAD_DIGITS);
    name->text[DASH_AT] = '-';
    put_hex(&name->text[PART_AT], part, PART_DIGITS);
    name->text[MEDIA_STAGING_NAME_BYTES] = '\0';
    return (core_str_t){.ptr = name->text, .len = MEDIA_STAGING_NAME_BYTES};
}

bool media_is_staging(const char *text, size_t len) {
    return len >= MEDIA_STAGING_PREFIX_BYTES && memcmp(text, STAGING_PREFIX, MEDIA_STAGING_PREFIX_BYTES) == 0;
}

static bool hex_value(char digit, uint32_t *value) {
    for (uint32_t index = 0; index < HEX_BASE; index++) {
        if (HEX_DIGITS[index] != digit) continue;
        *value = index;
        return true;
    }
    return false;
}

static bool hex_run(const char *text, uint32_t digits, uint32_t *value) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < digits; index++) {
        uint32_t digit = 0;
        if (!hex_value(text[index], &digit)) return false;
        total = total * HEX_BASE + digit;
    }
    *value = total;
    return true;
}

bool media_final_hash(const char *text, size_t len, unsigned char *hash) {
    if (len != MEDIA_FINAL_NAME_BYTES) return false;
    for (uint32_t index = 0; index < MEDIA_HASH_BYTES; index++) {
        uint32_t value = 0;
        if (!hex_run(&text[BYTE_DIGITS * index], BYTE_DIGITS, &value) || value > BYTE_MASK) return false;
        hash[index] = value & BYTE_MASK;
    }
    return true;
}

bool media_staging_upload(const char *text, size_t len, uint32_t *upload) {
    uint32_t part = 0;
    if (len != MEDIA_STAGING_NAME_BYTES || !media_is_staging(text, len) || text[DASH_AT] != '-') return false;
    if (!hex_run(&text[UPLOAD_AT], UPLOAD_DIGITS, upload) || !hex_run(&text[PART_AT], PART_DIGITS, &part)) return false;
    return *upload != 0 && part < MEDIA_PARTS_MAX;
}
