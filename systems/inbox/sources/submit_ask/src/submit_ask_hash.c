#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

bool submit_ask_narrow_u8(uint64_t value, uint8_t *out) {
    if (value > UINT8_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool submit_ask_narrow_u16(uint64_t value, uint16_t *out) {
    if (value > UINT16_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool submit_ask_narrow_u32(uint64_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool submit_ask_site_char_ok(uint8_t byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '-' || byte == '_';
}

bool submit_ask_site_name_valid(const uint8_t *name, uint32_t length) {
    if (name == NULL || length == 0 || length > SOURCES_SUBMIT_SITE_NAME_MAX) return false;
    for (uint32_t index = 0; index < length; index++) {
        if (!submit_ask_site_char_ok(name[index])) return false;
    }
    return true;
}

bool submit_ask_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) {
        seen |= bytes[index];
    }
    return seen == 0;
}

static bool submit_ask_hex_nibble(uint8_t byte, uint8_t *out_value) {
    uint32_t digit = 0;
    if (byte >= '0' && byte <= '9') {
        digit = (uint32_t)(byte - '0');
        return submit_ask_narrow_u8(digit, out_value);
    }
    if (byte >= 'a' && byte <= 'f') {
        digit = (uint32_t)(byte - 'a') + 10U;
        return submit_ask_narrow_u8(digit, out_value);
    }
    return false;
}

bool submit_ask_parse_sha256_hex(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    if (text.ptr == NULL || text.len != SOURCES_HASH_BYTES * 2U) return false;
    for (size_t index = 0; index < SOURCES_HASH_BYTES; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        uint8_t first = (uint8_t)text.ptr[index * 2U];
        uint8_t second = (uint8_t)text.ptr[index * 2U + 1U];
        uint32_t combined;
        if (!submit_ask_hex_nibble(first, &high) || !submit_ask_hex_nibble(second, &low)) return false;
        combined = ((uint32_t)high << 4U) | (uint32_t)low;
        if (!submit_ask_narrow_u8(combined, &out_hash[index])) return false;
    }
    return !submit_ask_all_zero(out_hash, SOURCES_HASH_BYTES);
}

static void submit_ask_encode_u32_le(uint32_t value, uint8_t out[4]) {
    (void)submit_ask_narrow_u8(value & 0xFFU, &out[0]);
    (void)submit_ask_narrow_u8((value >> 8U) & 0xFFU, &out[1]);
    (void)submit_ask_narrow_u8((value >> 16U) & 0xFFU, &out[2]);
    (void)submit_ask_narrow_u8((value >> 24U) & 0xFFU, &out[3]);
}

bool submit_ask_worker_hash(uint32_t person, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    static const char prefix[] = "inbox:worker:";
    uint8_t buf[sizeof prefix - 1U + 4U];
    if (person == 0 || out_hash == NULL) return false;
    memcpy(buf, prefix, sizeof prefix - 1U);
    submit_ask_encode_u32_le(person, buf + sizeof prefix - 1U);
    return sha256_of(buf, sizeof buf, out_hash);
}

static bool submit_ask_append_site(uint8_t *buf, size_t *pos, core_str_t site) {
    uint8_t site_len = 0;
    if (!submit_ask_narrow_u8(site.len, &site_len)) return false;
    buf[*pos] = site_len;
    *pos += 1U;
    memcpy(buf + *pos, site.ptr, site.len);
    *pos += site.len;
    return true;
}

bool submit_ask_dedup_hash(core_str_t site, const uint8_t ext_id_hash[SOURCES_HASH_BYTES],
                           uint8_t out_hash[SOURCES_HASH_BYTES]) {
    static const char prefix[] = "inbox:mail:dedup:";
    uint8_t buf[sizeof prefix - 1U + 1U + SOURCES_SUBMIT_SITE_NAME_MAX + SOURCES_HASH_BYTES];
    size_t pos = sizeof prefix - 1U;
    if (site.ptr == NULL || ext_id_hash == NULL || out_hash == NULL) return false;
    if (site.len == 0 || site.len > SOURCES_SUBMIT_SITE_NAME_MAX) return false;
    memcpy(buf, prefix, pos);
    if (!submit_ask_append_site(buf, &pos, site)) return false;
    memcpy(buf + pos, ext_id_hash, SOURCES_HASH_BYTES);
    pos += SOURCES_HASH_BYTES;
    return sha256_of(buf, pos, out_hash);
}
