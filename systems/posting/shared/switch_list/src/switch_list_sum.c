#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/switch_list/src/switch_list_internal.h"

static const char switch_list_sum_hex_digits[16] = "0123456789abcdef";

static void switch_list_put_u64(uint8_t *out, uint64_t value) {
    for (size_t index = 0; index < 8u; index++) {
        uint64_t low = value & 0xFFu;
        memcpy(out + index, &low, 1u);
        value >>= 8;
    }
}

static void switch_list_put_u32(uint8_t *out, uint32_t value) {
    for (size_t index = 0; index < 4u; index++) {
        uint32_t low = value & 0xFFu;
        memcpy(out + index, &low, 1u);
        value >>= 8;
    }
}

static void switch_list_pack(const switch_list_item *item, int64_t now_utc, uint8_t out[SWITCH_LIST_PACKED_BYTES]) {
    uint64_t due_bits = 0;
    memcpy(out, item->post_id, SWITCH_LIST_ID_BYTES);
    memcpy(out + SWITCH_LIST_PACK_PUB, item->pub_id, SWITCH_LIST_ID_BYTES);
    memcpy(&due_bits, &item->due_utc, sizeof due_bits);
    switch_list_put_u64(out + SWITCH_LIST_PACK_DUE, due_bits);
    switch_list_put_u32(out + SWITCH_LIST_PACK_REVISION, item->revision);
    out[SWITCH_LIST_PACK_KIND] = item->kind;
    out[SWITCH_LIST_PACK_WAITS] = item->waits;
    out[SWITCH_LIST_PACK_UNDER_WAY] = item->is_under_way;
    switch_list_put_u64(out + SWITCH_LIST_PACK_PLACE, item->place_sum);
    out[SWITCH_LIST_PACK_WHEN] = switch_list_when(item, now_utc);
}

static void switch_list_sum_hex(char *out, const uint8_t *digest, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint32_t wide = digest[index];
        out[index * 2u] = switch_list_sum_hex_digits[wide >> 4];
        out[index * 2u + 1u] = switch_list_sum_hex_digits[wide & 15u];
    }
}

static bool switch_list_digest_item(const switch_list_item *item, int64_t now_utc, uint8_t xor_sum[SHA256_BYTES]) {
    uint8_t packed[SWITCH_LIST_PACKED_BYTES];
    uint8_t digest[SHA256_BYTES];
    switch_list_pack(item, now_utc, packed);
    if (!sha256_of(packed, sizeof packed, digest)) return false;
    for (size_t index = 0; index < SHA256_BYTES; index++) xor_sum[index] ^= digest[index];
    return true;
}

static bool switch_list_sum_scan(const switch_list_ask *ask, switch_list_sum *out, uint8_t xor_sum[SHA256_BYTES]) {
    for (uint32_t place = 0; place < ask->places; place++) {
        switch_list_item item;
        if (!switch_list_read_place(ask, place, &item)) continue;
        if (!switch_list_digest_item(&item, ask->now_utc, xor_sum)) return false;
        out->count++;
    }
    return true;
}

static bool switch_list_sum_digest(const switch_list_ask *ask, switch_list_sum *out, uint8_t digest[SHA256_BYTES]) {
    uint8_t joined[SWITCH_LIST_JOIN_BYTES];
    uint8_t xor_sum[SHA256_BYTES];
    memset(xor_sum, 0, sizeof xor_sum);
    if (!switch_list_sum_scan(ask, out, xor_sum)) return false;
    joined[0] = ask->channel;
    switch_list_put_u32(joined + 1u, out->count);
    memcpy(joined + SWITCH_LIST_JOIN_XOR, xor_sum, SHA256_BYTES);
    if (!sha256_of(joined, sizeof joined, digest)) return false;
    return true;
}

void switch_list_sum_of(const switch_list_ask *ask, switch_list_sum *out) {
    uint8_t digest[SHA256_BYTES];
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (ask == NULL || ask->read == NULL || !switch_list_sum_digest(ask, out, digest)) {
        *out = (switch_list_sum){.count = UINT32_MAX};
        return;
    }
    switch_list_sum_hex(out->code, digest, SWITCH_LIST_CODE_HALF_BYTES);
}

bool switch_list_code_fits(const switch_list_sum *sum, core_str_t given) {
    if (sum == NULL) return false;
    if (sum->count == 0) return true;
    if (given.ptr == NULL || given.len != SWITCH_LIST_CODE_CHARS || sum->code[0] == '\0') return false;
    return memcmp(given.ptr, sum->code, SWITCH_LIST_CODE_CHARS) == 0;
}
