#include <string.h>

#include "systems/inbox/mail/mail_actor/src/mail_actor_internal.h"

static const char *const mail_actor_reasons[] = {
    "ok",
    "Reply not found.",
    "Reply is not in approved state.",
    "Reply approval metadata does not match.",
    "Thread has been erased.",
    "Thread has no open messages.",
    "Reply disclosure flag does not match model authorship.",
    "Recipient blob is missing or unavailable.",
    "Reply or recipient blob length exceeds channel limits.",
    "Another reply is already in flight for this thread.",
    "Outbound replies are not supported on this channel.",
    "Reply text has been swept by retention.",
};

bool mail_actor_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0U;
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool mail_actor_valid_channel(uint8_t channel) {
    return channel >= 1U && channel <= MAIL_CHANNELS_MAX;
}

int64_t mail_actor_time_seconds(int64_t time_us) {
    int64_t secs;
    int64_t rem;
    if (time_us <= 0) return 0;
    secs = time_us / MAIL_ACTOR_TIME_US_PER_S;
    rem = time_us % MAIL_ACTOR_TIME_US_PER_S;
    return rem < 0 ? secs - 1 : secs;
}

void mail_actor_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1U;
}

void mail_actor_recount(mail_actor_book *book) {
    uint32_t recipients = 0U;
    uint32_t flights = 0U;
    for (uint32_t index = 0; index < MAIL_ACTOR_RECIPIENTS_CAP; index++) {
        if (book->recipients[index].used != 0U) recipients += 1U;
    }
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        if (book->flights[index].used != 0U) flights += 1U;
    }
    book->recipient_count = recipients;
    book->flight_count = flights;
}

uint32_t mail_actor_recipient_slot(const mail_actor_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (book == NULL || thread_id == NULL) return MAIL_ACTOR_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_ACTOR_RECIPIENTS_CAP; index++) {
        if (book->recipients[index].used == 0U) continue;
        if (memcmp(book->recipients[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_ACTOR_NO_SLOT;
}

uint32_t mail_actor_flight_slot(const mail_actor_book *book, const uint8_t reply_id[MAIL_ID_BYTES]) {
    if (book == NULL || reply_id == NULL) return MAIL_ACTOR_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        if (book->flights[index].used == 0U) continue;
        if (memcmp(book->flights[index].reply_id, reply_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_ACTOR_NO_SLOT;
}

uint32_t mail_actor_free_recipient(const mail_actor_book *book) {
    for (uint32_t index = 0; index < MAIL_ACTOR_RECIPIENTS_CAP; index++) {
        if (book->recipients[index].used == 0U) return index;
    }
    return MAIL_ACTOR_NO_SLOT;
}

uint32_t mail_actor_free_flight(const mail_actor_book *book) {
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        if (book->flights[index].used == 0U) return index;
    }
    return MAIL_ACTOR_NO_SLOT;
}

bool mail_actor_thread_live(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (messages == NULL || thread_id == NULL) return false;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state != MAIL_STATE_NEW && slot->state != MAIL_STATE_SEEN) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

const mail_actor_recipient *mail_actor_find_recipient(const mail_actor_book *book,
                                                      const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_actor_recipient_slot(book, thread_id);
    return slot == MAIL_ACTOR_NO_SLOT ? NULL : &book->recipients[slot];
}

const mail_actor_flight *mail_actor_find_flight(const mail_actor_book *book,
                                                const uint8_t reply_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_actor_flight_slot(book, reply_id);
    return slot == MAIL_ACTOR_NO_SLOT ? NULL : &book->flights[slot];
}

const mail_actor_flight *mail_actor_flight_for_thread(const mail_actor_book *book,
                                                      const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (book == NULL || thread_id == NULL) return NULL;
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        if (book->flights[index].used == 0U) continue;
        if (memcmp(book->flights[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return &book->flights[index];
    }
    return NULL;
}

const char *mail_actor_reason_text(uint8_t reason) {
    size_t count = sizeof mail_actor_reasons / sizeof mail_actor_reasons[0];
    if (reason >= count) return "Unknown send refusal reason.";
    return mail_actor_reasons[reason];
}

const char *mail_actor_unsupported_text(void) {
    return mail_actor_reasons[MAIL_ACTOR_REFUSE_UNSUPPORTED];
}
