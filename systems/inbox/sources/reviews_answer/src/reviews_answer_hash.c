#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static bool reviews_answer_hash_prefixed(const char *prefix, core_str_t value,
                                         uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[REVIEWS_ANSWER_PREIMAGE_BYTES];
    core_buf_t buf;
    if (out_hash == NULL || value.ptr == NULL || value.len == 0) return false;
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    core_buf_put_str(&buf, value);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

static void reviews_answer_put_nine_digits(core_buf_t *buf, uint32_t nanos) {
    static const char digit_chars[10] = "0123456789";
    char digits[9];
    uint32_t value = nanos;
    for (size_t step = sizeof digits; step > 0; step--) {
        digits[step - 1] = digit_chars[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
    core_buf_put(buf, digits, sizeof digits);
}

bool reviews_answer_thread_hash(core_str_t review_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return reviews_answer_hash_prefixed("gmb:thread:", review_id, out_hash);
}

bool reviews_answer_sender_hash(core_str_t review_name, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return reviews_answer_hash_prefixed("gmb:name:", review_name, out_hash);
}

bool reviews_answer_ext_hash(core_str_t review_id, const reviews_answer_stamp *updated,
                             uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[REVIEWS_ANSWER_PREIMAGE_BYTES];
    core_buf_t buf;
    if (out_hash == NULL || updated == NULL || updated->utc < 0) return false;
    if (review_id.ptr == NULL || review_id.len == 0) return false;
    if (updated->nanos > SOURCES_REVIEWS_NANOS_MAX) return false;
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("gmb:rev:"));
    core_buf_put_str(&buf, review_id);
    core_buf_put_char(&buf, ':');
    core_buf_put_u64(&buf, (uint64_t)updated->utc);
    core_buf_put_char(&buf, '.');
    reviews_answer_put_nine_digits(&buf, updated->nanos);
    if (core_buf_overflow(&buf)) return false;
    return sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
}

bool reviews_answer_text_hash(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    if (out_hash == NULL) return false;
    if (text.len > 0 && text.ptr == NULL) return false;
    return sha256_of(text.len > 0 ? text.ptr : "", text.len, out_hash);
}
