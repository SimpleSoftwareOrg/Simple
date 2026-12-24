#include "systems/posting/shared/posting_calls/posting_calls.h"

#include <stdbool.h>

static bool makes_a_post(uint16_t operation) {
    return operation == POSTING_CALLS_SEND || operation == POSTING_CALLS_PUBLISH;
}

void posting_calls_note_started(posting_book_pub *pub, uint16_t operation) {
    if (operation == POSTING_CALLS_EDIT) posting_book_note_change(pub, POSTING_BOOK_CHANGE_CALL_OUT);
    if (!makes_a_post(operation)) return;
    pub->sent.is_under_way = 1u;
    posting_book_note_call(pub);
}

void posting_calls_note_left(posting_book_pub *pub, uint16_t operation) {
    if (makes_a_post(operation)) pub->sent.has_left = 1u;
}

static bool stays_open(uint8_t result) {
    return result == POSTING_CALLS_AUTH_REFUSED || result == POSTING_CALLS_QUEUE_BUSY || result == POSTING_CALLS_RATE_LIMITED;
}

static bool is_refused_unsent(const posting_calls_end *end) {
    if (end->result != POSTING_CALLS_CONTENT_REFUSED) return false;
    return end->http_status == 0 && end->outcome <= POSTING_CALLS_NOT_SENT;
}

static posting_book_change change_after(const posting_calls_end *end) {
    if (stays_open(end->result)) return POSTING_BOOK_CHANGE_NONE;
    return is_refused_unsent(end) ? POSTING_BOOK_CHANGE_UNSENT : POSTING_BOOK_CHANGE_SENT;
}

static void note_answer(posting_book_pub *pub, const posting_calls_end *end) {
    pub->is_answered = end->result == POSTING_CALLS_LIVE || end->result == POSTING_CALLS_UNKNOWN ? 1u : 0u;
    pub->sent.is_under_way &= pub->is_answered;
    pub->sent.has_left &= pub->is_answered;
}

static void note_deletion(posting_book_pub *pub, uint8_t result) {
    if (result == POSTING_CALLS_UNKNOWN) posting_book_note_deletion(pub, POSTING_BOOK_DELETION_LOST);
    if (result == POSTING_CALLS_CONTENT_REFUSED) posting_book_note_deletion(pub, POSTING_BOOK_DELETION_REFUSED);
}

static posting_book_call call_after(const posting_calls_end *end) {
    if (end->result == POSTING_CALLS_LIVE) return POSTING_BOOK_CALL_ANSWERED_LIVE;
    if (end->result == POSTING_CALLS_UNKNOWN && end->step != POSTING_CALLS_CONTAINER) return POSTING_BOOK_CALL_LOST;
    return POSTING_BOOK_CALL_LEFT_NOTHING;
}

void posting_calls_note_ended(posting_book_pub *pub, const posting_calls_end *end) {
    note_answer(pub, end);
    if (end->operation == POSTING_CALLS_DELETE) note_deletion(pub, end->result);
    if (end->operation == POSTING_CALLS_EDIT) posting_book_note_change(pub, change_after(end));
    if (!makes_a_post(end->operation)) return;
    if (is_refused_unsent(end) && pub->is_lost == 0) posting_book_note_change(pub, POSTING_BOOK_CHANGE_UNSENT);
    posting_book_note_call_ended(pub, call_after(end));
}
