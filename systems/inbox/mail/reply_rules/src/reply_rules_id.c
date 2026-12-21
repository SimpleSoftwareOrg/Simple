#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

enum {
    REPLY_RULES_TIME_US_PER_S = 1000000,
    REPLY_RULES_ID_PREIMAGE_BYTES = MAIL_ID_BYTES + MAIL_ID_BYTES
};

bool mail_replies_derive_id(const uint8_t thread_id[MAIL_ID_BYTES], const uint8_t nonce[MAIL_ID_BYTES],
                            uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[REPLY_RULES_ID_PREIMAGE_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (thread_id == NULL || nonce == NULL || out_id == NULL) return false;
    memcpy(preimage, thread_id, MAIL_ID_BYTES);
    memcpy(preimage + MAIL_ID_BYTES, nonce, MAIL_ID_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

bool mail_reply_derive_msg_id(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES],
                              const uint8_t thread_hash[MAIL_HASH_BYTES], uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[1 + MAIL_HASH_BYTES + MAIL_HASH_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (ext_hash == NULL || thread_hash == NULL || out_id == NULL) return false;
    preimage[0] = channel;
    memcpy(preimage + 1, ext_hash, MAIL_HASH_BYTES);
    memcpy(preimage + 1 + MAIL_HASH_BYTES, thread_hash, MAIL_HASH_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

bool mail_reply_derive_thread_id(uint8_t channel, const uint8_t thread_hash[MAIL_HASH_BYTES],
                                 uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[1 + MAIL_HASH_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (thread_hash == NULL || out_id == NULL) return false;
    preimage[0] = channel;
    memcpy(preimage + 1, thread_hash, MAIL_HASH_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

int64_t mail_reply_time_seconds(int64_t time_us) {
    int64_t secs = time_us / REPLY_RULES_TIME_US_PER_S;
    int64_t rem = time_us % REPLY_RULES_TIME_US_PER_S;
    if (rem < 0) secs -= 1;
    return secs;
}

int64_t mail_reply_add_days_sat(int64_t base_utc, uint16_t days) {
    int64_t delta = (int64_t)days * (int64_t)MAIL_SECONDS_PER_DAY;
    if (base_utc > INT64_MAX - delta) return INT64_MAX;
    return base_utc + delta;
}

int64_t mail_reply_add_window_sat(int64_t base_utc, uint32_t window_s) {
    int64_t delta = (int64_t)window_s;
    if (base_utc > INT64_MAX - delta) return INT64_MAX;
    return base_utc + delta;
}
