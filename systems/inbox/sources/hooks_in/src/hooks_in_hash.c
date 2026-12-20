#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

typedef struct hooks_in_label_wrap {
    const char *prefix;
    const char *suffix;
} hooks_in_label_wrap;

static bool hash_labeled(const char *prefix, core_str_t value, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[HOOKS_IN_PREIMAGE_BYTES];
    core_buf_t buf;
    if (out_hash == NULL || value.ptr == NULL || value.len == 0 || value.len > HOOKS_IN_ID_MAX_BYTES) {
        return false;
    }
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    core_buf_put_str(&buf, value);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

static bool valid_label_input(const hooks_in_label_wrap *wrap, uint8_t product,
                              core_str_t value, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    if (wrap == NULL || out_hash == NULL || !hooks_in_valid_product(product)) return false;
    return value.ptr != NULL && value.len > 0 && value.len <= HOOKS_IN_ID_MAX_BYTES;
}

static bool hash_product_labeled(const hooks_in_label_wrap *wrap, uint8_t product,
                                 core_str_t value, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[HOOKS_IN_PREIMAGE_BYTES];
    core_buf_t buf;
    char product_digit = product == SOURCES_HOOK_PRODUCT_PAGE ? '1' : '2';
    if (!valid_label_input(wrap, product, value, out_hash)) return false;
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(wrap->prefix));
    core_buf_put_char(&buf, product_digit);
    core_buf_put_char(&buf, ':');
    core_buf_put_str(&buf, value);
    if (wrap->suffix != NULL) core_buf_put_str(&buf, core_str_from_cstr(wrap->suffix));
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

static void put_le64(core_buf_t *buf, uint64_t value) {
    unsigned char bytes[8];
    for (size_t index = 0; index < 8; index++) {
        uint64_t piece = (value >> (index * 8U)) & 0xFFU;
        memcpy(&bytes[index], &piece, 1);
    }
    core_buf_put(buf, (const char *)bytes, sizeof bytes);
}

bool hooks_in_account_hash(core_str_t account_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return hash_labeled("hook:acct:", account_id, out_hash);
}

bool hooks_in_text_hash(const unsigned char *bytes, size_t length, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    if (out_hash == NULL) return false;
    if (length > 0 && bytes == NULL) return false;
    return sha256_of(length > 0 ? bytes : (const unsigned char *)"", length, out_hash);
}

bool hooks_in_dm_ext_hash(uint8_t product, core_str_t mid, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    hooks_in_label_wrap wrap = {.prefix = "hook:dm:", .suffix = NULL};
    return hash_product_labeled(&wrap, product, mid, out_hash);
}

bool hooks_in_thread_hash(uint8_t product, core_str_t thread_ref, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    hooks_in_label_wrap wrap = {.prefix = "hook:thread:", .suffix = NULL};
    return hash_product_labeled(&wrap, product, thread_ref, out_hash);
}

bool hooks_in_comment_add_hash(uint8_t product, core_str_t comment_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    hooks_in_label_wrap wrap = {.prefix = "hook:cmt:", .suffix = ":add"};
    return hash_product_labeled(&wrap, product, comment_id, out_hash);
}

static void write_edit_preimage(core_buf_t *buf, const hooks_in_edit_ref *ref) {
    char product_digit = ref->product == SOURCES_HOOK_PRODUCT_PAGE ? '1' : '2';
    uint64_t safe_time = ref->item_utc < 0 ? 0U : (uint64_t)ref->item_utc;
    core_buf_put_str(buf, core_str_from_cstr("hook:cmt:"));
    core_buf_put_char(buf, product_digit);
    core_buf_put_char(buf, ':');
    core_buf_put_str(buf, ref->comment_id);
    core_buf_put_str(buf, core_str_from_cstr(":edited:"));
    put_le64(buf, safe_time);
}

bool hooks_in_comment_edit_hash(const hooks_in_edit_ref *ref, const uint8_t text_hash[SOURCES_HASH_BYTES],
                                uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[HOOKS_IN_PREIMAGE_BYTES];
    core_buf_t buf;
    if (ref == NULL || out_hash == NULL || text_hash == NULL || !hooks_in_valid_product(ref->product)) return false;
    if (ref->comment_id.ptr == NULL || ref->comment_id.len == 0 || ref->comment_id.len > HOOKS_IN_ID_MAX_BYTES) {
        return false;
    }
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    write_edit_preimage(&buf, ref);
    core_buf_put(&buf, (const char *)text_hash, SOURCES_HASH_BYTES);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}
