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
    "A person rewrite must change the text hash; disclosure stays set on model drafts.",
    "The channel answer window for this thread has already closed.",
    "Another reply for this thread is already ready and in flight.",
    "A reply with unknown outcome cannot be made ready until a person resolves it.",
    "The answer window exceeds the allowed maximum of 31536000 seconds.",
    "A reply with this thread and nonce already exists.",
    "The far-side answer window for this record has already closed.",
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

bool mail_reply_valid_retention(uint16_t days) {
    return days >= MAIL_RETENTION_MIN_DAYS && days <= MAIL_RETENTION_MAX_DAYS;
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

bool mail_reply_removal_older(const mail_reply_removal_item *left, const mail_reply_removal_item *right) {
    if (left->deadline_utc != right->deadline_utc) return left->deadline_utc < right->deadline_utc;
    return memcmp(left->reply_id, right->reply_id, MAIL_ID_BYTES) < 0;
}

static int64_t add_reply_days_sat(int64_t base_utc, uint16_t days) {
    int64_t delta = (int64_t)days * (int64_t)MAIL_SECONDS_PER_DAY;
    if (base_utc > INT64_MAX - delta) return INT64_MAX;
    return base_utc + delta;
}

uint16_t mail_reply_draft_days(const mail_replies_book *book, uint8_t channel) {
    uint16_t days = MAIL_REPLIES_DRAFT_MAX_DAYS;
    if (book == NULL || !mail_reply_valid_channel(channel)) return days;
    const mail_reply_retention_slot *slot = &book->retention[channel - 1U];
    if (slot->configured == 0U) return days;
    if (mail_reply_valid_retention(slot->closed_days) && slot->closed_days < days) days = slot->closed_days;
    if (mail_reply_valid_retention(slot->open_days) && slot->open_days < days) days = slot->open_days;
    return days;
}

uint16_t mail_reply_approved_days(const mail_replies_book *book, uint8_t channel) {
    uint16_t days = MAIL_REPLIES_APPROVED_MAX_DAYS;
    if (book == NULL || !mail_reply_valid_channel(channel)) return days;
    const mail_reply_retention_slot *slot = &book->retention[channel - 1U];
    if (slot->configured == 0U) return days;
    if (mail_reply_valid_retention(slot->open_days) && slot->open_days < MAIL_REPLIES_OPEN_DEFAULT_DAYS) {
        days = slot->open_days;
    }
    return days;
}

static int64_t reply_approved_anchor(const mail_reply_slot *slot) {
    if (slot->approved_utc > 0) return slot->approved_utc;
    if (slot->closed_utc > 0) return slot->closed_utc;
    return slot->created_utc;
}

int64_t mail_replies_deadline(const mail_replies_book *book, const mail_reply_slot *slot, uint8_t *out_reason) {
    int64_t anchor;
    uint16_t days;
    uint8_t reason = MAIL_REMOVE_OPEN_RETENTION;
    if (book == NULL || slot == NULL) return INT64_MAX;
    if (slot->sweep_due != 0U || slot->state == MAIL_REPLY_STATE_WITHDRAWN) {
        if (out_reason != NULL) *out_reason = MAIL_REMOVE_CLOSED_RETENTION;
        return slot->state == MAIL_REPLY_STATE_WITHDRAWN ? slot->closed_utc : 0;
    }
    anchor = slot->created_utc;
    days = mail_reply_draft_days(book, slot->channel);
    if (slot->state != MAIL_REPLY_STATE_DRAFTED) {
        anchor = reply_approved_anchor(slot);
        days = mail_reply_approved_days(book, slot->channel);
        reason = MAIL_REMOVE_CLOSED_RETENTION;
    }
    if (out_reason != NULL) *out_reason = reason;
    return add_reply_days_sat(anchor, days);
}

bool mail_reply_thread_older(const mail_reply_thread_slot *left, const mail_reply_thread_slot *right) {
    if (left->last_inbound_utc != right->last_inbound_utc) return left->last_inbound_utc < right->last_inbound_utc;
    if (left->opened_utc != right->opened_utc) return left->opened_utc < right->opened_utc;
    return memcmp(left->thread_id, right->thread_id, MAIL_ID_BYTES) < 0;
}

int64_t mail_reply_add_window_sat(int64_t base_utc, uint32_t window_s) {
    int64_t delta = (int64_t)window_s;
    if (base_utc > INT64_MAX - delta) return INT64_MAX;
    return base_utc + delta;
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

static uint8_t pick_closed_window(int64_t now_utc, int64_t record_close, int64_t channel_close,
                                  int64_t *out_closes_utc) {
    bool rec_hit = record_close > 0 && now_utc >= record_close;
    bool ch_hit = channel_close > 0 && now_utc >= channel_close;
    if (rec_hit && (!ch_hit || record_close <= channel_close)) {
        if (out_closes_utc != NULL) *out_closes_utc = record_close;
        return MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED;
    }
    if (ch_hit) {
        if (out_closes_utc != NULL) *out_closes_utc = channel_close;
        return MAIL_REPLY_REJECT_WINDOW_CLOSED;
    }
    if (out_closes_utc != NULL) *out_closes_utc = 0;
    return 0;
}

uint8_t mail_reply_window_check(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                                int64_t now_utc, int64_t *out_closes_utc) {
    uint32_t window_s = mail_replies_window_s(book, thread->channel);
    int64_t record_close = thread->has_record_close != 0 && thread->record_closes_utc > 0
                               ? thread->record_closes_utc : 0;
    int64_t channel_close = window_s > 0 ? mail_reply_add_window_sat(thread->last_inbound_utc, window_s) : 0;
    return pick_closed_window(now_utc, record_close, channel_close, out_closes_utc);
}
