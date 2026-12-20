#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/mail/messages/src/messages_internal.h"

enum {
    MAIL_TIME_US_PER_S = 1000000,
    MAIL_ID_PREIMAGE_BYTES = 1 + MAIL_HASH_BYTES + MAIL_HASH_BYTES,
    MAIL_THREAD_PREIMAGE_BYTES = 1 + MAIL_HASH_BYTES
};

bool mail_all_zero(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool mail_valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= MAIL_CHANNELS_MAX;
}

bool mail_valid_retention(uint16_t days) {
    return days >= MAIL_RETENTION_MIN_DAYS && days <= MAIL_RETENTION_MAX_DAYS;
}

int64_t mail_time_seconds(int64_t time_us) {
    int64_t secs = time_us / MAIL_TIME_US_PER_S;
    int64_t rem = time_us % MAIL_TIME_US_PER_S;
    if (rem < 0) secs -= 1;
    return secs;
}

bool mail_messages_derive_id(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES],
                             const uint8_t thread_hash[MAIL_HASH_BYTES], uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[MAIL_ID_PREIMAGE_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (ext_hash == NULL || thread_hash == NULL || out_id == NULL) return false;
    preimage[0] = channel;
    memcpy(preimage + 1, ext_hash, MAIL_HASH_BYTES);
    memcpy(preimage + 1 + MAIL_HASH_BYTES, thread_hash, MAIL_HASH_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

bool mail_messages_derive_thread_id(uint8_t channel, const uint8_t thread_hash[MAIL_HASH_BYTES],
                                    uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[MAIL_THREAD_PREIMAGE_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (thread_hash == NULL || out_id == NULL) return false;
    preimage[0] = channel;
    memcpy(preimage + 1, thread_hash, MAIL_HASH_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

bool mail_messages_can_move(uint8_t from_state, uint8_t to_state) {
    if (to_state == MAIL_STATE_SEEN) return from_state == MAIL_STATE_NEW;
    if (to_state == MAIL_STATE_ANSWERED) return from_state == MAIL_STATE_NEW || from_state == MAIL_STATE_SEEN;
    if (to_state == MAIL_STATE_DROPPED) return from_state == MAIL_STATE_NEW || from_state == MAIL_STATE_SEEN;
    if (to_state == MAIL_STATE_REMOVED) {
        return from_state >= MAIL_STATE_NEW && from_state <= MAIL_STATE_DROPPED;
    }
    return false;
}

uint16_t mail_open_days(const mail_messages_book *book, uint8_t channel) {
    if (book == NULL || !mail_valid_channel(channel)) return MAIL_RETENTION_OPEN_DEFAULT_DAYS;
    uint16_t days = book->retention[channel - 1].open_days;
    if (!mail_valid_retention(days)) return MAIL_RETENTION_OPEN_DEFAULT_DAYS;
    return days;
}

uint16_t mail_closed_days(const mail_messages_book *book, uint8_t channel) {
    if (book == NULL || !mail_valid_channel(channel)) return MAIL_RETENTION_CLOSED_DEFAULT_DAYS;
    uint16_t days = book->retention[channel - 1].closed_days;
    if (!mail_valid_retention(days)) return MAIL_RETENTION_CLOSED_DEFAULT_DAYS;
    return days;
}

static int64_t add_days_sat(int64_t base_utc, uint16_t days) {
    int64_t delta = (int64_t)days * (int64_t)MAIL_SECONDS_PER_DAY;
    if (base_utc > INT64_MAX - delta) return INT64_MAX;
    return base_utc + delta;
}

int64_t mail_messages_deadline(const mail_messages_book *book, const mail_message_slot *slot,
                               uint8_t *out_reason) {
    if (book == NULL || slot == NULL) return INT64_MAX;
    int64_t open_limit = add_days_sat(slot->received_utc, mail_open_days(book, slot->channel));
    uint8_t reason = MAIL_REMOVE_OPEN_RETENTION;
    int64_t limit = open_limit;
    if (slot->state == MAIL_STATE_ANSWERED || slot->state == MAIL_STATE_DROPPED) {
        int64_t closed_limit = add_days_sat(slot->closed_utc, mail_closed_days(book, slot->channel));
        if (closed_limit < limit) {
            limit = closed_limit;
            reason = MAIL_REMOVE_CLOSED_RETENTION;
        }
    }
    if (out_reason != NULL) *out_reason = reason;
    return limit;
}

bool mail_message_older(const mail_message_slot *left, const mail_message_slot *right) {
    if (left->received_utc != right->received_utc) return left->received_utc < right->received_utc;
    return memcmp(left->message_id, right->message_id, MAIL_ID_BYTES) < 0;
}

bool mail_removal_older(const mail_removal_item *left, const mail_removal_item *right) {
    if (left->deadline_utc != right->deadline_utc) return left->deadline_utc < right->deadline_utc;
    return memcmp(left->message_id, right->message_id, MAIL_ID_BYTES) < 0;
}
