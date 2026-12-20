#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/mail/replies/src/replies_internal.h"

enum {
    MAIL_REPLY_TIME_US_PER_S = 1000000,
    MAIL_REPLY_ID_PREIMAGE_BYTES = MAIL_ID_BYTES + MAIL_ID_BYTES
};

static const char *const MAIL_REPLY_REASON_TEXTS[] = {
    "ok",
    "The replies table has 256 open replies and cannot accept another draft.",
    "The reply id does not exist in the replies state.",
    "The thread id has no recorded inbound message and recipient mark.",
    "The request carries an invalid field value or non-zero reserved bytes.",
    "The hash field is all zeroes or malformed.",
    "The channel number is outside 1 to 16.",
    "The author kind must be person or model.",
    "A person identifier greater than zero is required for this action.",
    "The reply cannot make that state transition from its current state.",
    "The approved hash or revision does not match the current draft.",
    "A person rewrite must change the text hash to clear the disclosure flag.",
    "The channel answer window for this thread has already closed.",
    "Another reply for this thread is already ready and in flight.",
    "A reply with unknown outcome cannot be made ready until a person resolves it.",
    "The answer window exceeds the allowed maximum of 31536000 seconds.",
    "A reply with this thread and nonce already exists.",
};

static const uint8_t MAIL_REPLY_MOVE_OK[8][8] = {
    {0, 1, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 1},
    {0, 1, 0, 1, 0, 0, 0, 1},
    {0, 1, 0, 0, 1, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 1},
    {0, 0, 0, 0, 1, 1, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
};

bool mail_reply_all_zero(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool mail_reply_valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= MAIL_CHANNELS_MAX;
}

bool mail_reply_valid_author(uint8_t author_kind, uint32_t person) {
    if (author_kind == MAIL_AUTHOR_PERSON) return person >= 1;
    if (author_kind == MAIL_AUTHOR_MODEL) return person == 0;
    return false;
}

bool mail_reply_is_open_state(uint8_t state) {
    return state == MAIL_REPLY_STATE_DRAFTED || state == MAIL_REPLY_STATE_APPROVED ||
           state == MAIL_REPLY_STATE_READY || state == MAIL_REPLY_STATE_FAILED ||
           state == MAIL_REPLY_STATE_UNKNOWN;
}

bool mail_reply_is_closed_state(uint8_t state) {
    return state == MAIL_REPLY_STATE_SENT || state == MAIL_REPLY_STATE_WITHDRAWN;
}

bool mail_replies_can_move(uint8_t from_state, uint8_t to_state) {
    if (from_state > MAIL_REPLY_STATE_WITHDRAWN || to_state > MAIL_REPLY_STATE_WITHDRAWN) return false;
    return MAIL_REPLY_MOVE_OK[from_state][to_state] != 0;
}

const char *mail_replies_reason_text(uint8_t reason) {
    size_t count = sizeof MAIL_REPLY_REASON_TEXTS / sizeof MAIL_REPLY_REASON_TEXTS[0];
    if (reason >= count) return "Unknown reply rejection reason.";
    return MAIL_REPLY_REASON_TEXTS[reason];
}

bool mail_replies_derive_id(const uint8_t thread_id[MAIL_ID_BYTES], const uint8_t nonce[MAIL_ID_BYTES],
                            uint8_t out_id[MAIL_ID_BYTES]) {
    uint8_t preimage[MAIL_REPLY_ID_PREIMAGE_BYTES];
    uint8_t digest[MAIL_HASH_BYTES];
    if (thread_id == NULL || nonce == NULL || out_id == NULL) return false;
    memcpy(preimage, thread_id, MAIL_ID_BYTES);
    memcpy(preimage + MAIL_ID_BYTES, nonce, MAIL_ID_BYTES);
    if (!sha256_of(preimage, sizeof preimage, digest)) return false;
    memcpy(out_id, digest, MAIL_ID_BYTES);
    return true;
}

int64_t mail_reply_time_seconds(int64_t time_us) {
    int64_t secs = time_us / MAIL_REPLY_TIME_US_PER_S;
    int64_t rem = time_us % MAIL_REPLY_TIME_US_PER_S;
    if (rem < 0) secs -= 1;
    return secs;
}

bool mail_reply_older(const mail_reply_slot *left, const mail_reply_slot *right) {
    if (left->created_utc != right->created_utc) return left->created_utc < right->created_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

bool mail_reply_closed_older(const mail_reply_slot *left, const mail_reply_slot *right) {
    if (left->closed_utc != right->closed_utc) return left->closed_utc < right->closed_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

bool mail_reply_thread_older(const mail_reply_thread_slot *left, const mail_reply_thread_slot *right) {
    if (left->last_inbound_utc != right->last_inbound_utc) return left->last_inbound_utc < right->last_inbound_utc;
    if (left->opened_utc != right->opened_utc) return left->opened_utc < right->opened_utc;
    return memcmp(left->thread_id, right->thread_id, MAIL_ID_BYTES) < 0;
}

bool mail_reply_window_closed(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                              int64_t now_utc, int64_t *out_closes_utc) {
    int64_t closes_utc = 0;
    if (!mail_replies_window_closes_utc(book, thread, &closes_utc)) {
        if (out_closes_utc != NULL) *out_closes_utc = 0;
        return false;
    }
    if (out_closes_utc != NULL) *out_closes_utc = closes_utc;
    return now_utc >= closes_utc;
}
