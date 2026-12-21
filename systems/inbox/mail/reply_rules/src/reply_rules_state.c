#include <stddef.h>
#include <stdint.h>

#include "systems/inbox/mail/reply_rules/reply_rules.h"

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
