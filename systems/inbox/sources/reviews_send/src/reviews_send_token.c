#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

void reviews_send_emit_token_request(const ev_head *head, const outcall_go *event, reviews_shared_token *token,
                                     ev_out *out) {
    unsigned char *tail;
    if (!reviews_shared_token_build(event, head->seq, token)) return;
    tail = reviews_send_emit_request(out, &token->fixed, token->tail_bytes);
    if (tail == NULL) return;
    memcpy(tail, token->tail, token->tail_bytes);
    ev_commit(out);
}

static bool reviews_send_token_taken(const outcall_answered *event) {
    if (event->outcome != REVIEWS_SEND_DRIVER_ANSWERED || event->status != REVIEWS_SEND_HTTP_OK) return false;
    return event->captured > 0U;
}

static bool reviews_send_token_refused(const outcall_answered *event) {
    if (event->outcome == REVIEWS_SEND_DRIVER_NO_SECRET) return true;
    if (event->outcome != REVIEWS_SEND_DRIVER_ANSWERED) return false;
    return event->status != REVIEWS_SEND_HTTP_TOO_MANY && event->status < HTTP_STATUS_SERVER_ERROR_FIRST;
}

static uint8_t reviews_send_token_failure(const outcall_answered *event) {
    if (reviews_send_token_refused(event)) return SOURCES_SEND_FAIL_BAD_CONFIG;
    if (event->outcome == REVIEWS_SEND_DRIVER_UNREACHABLE || event->outcome == REVIEWS_SEND_DRIVER_TLS) {
        return SOURCES_SEND_FAIL_UNREACHABLE;
    }
    return SOURCES_SEND_FAIL_NOT_SENT;
}

static void reviews_send_end_token(const outcall_answered *event, uint8_t fail_reason, ev_out *out) {
    reviews_send_done_arg done_arg = {.fail_reason = fail_reason};
    outcall_result result = {.go_seq = event->go_seq, .outcome = OUTCALL_OUTCOME_OK,
                             .http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0U,
                             .exchanged = event->exchanged != 0U ? 1U : 0U};
    if (fail_reason == SOURCES_SEND_FAIL_BAD_CONFIG) result.outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    else if (fail_reason != 0U) result.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    reviews_send_emit_result(out, &result);
}

static void reviews_send_judge_token(const reviews_send_book *book, const reviews_send_item *item,
                                     const outcall_answered *event, ev_out *out) {
    uint8_t fail_reason = 0U;
    if (!reviews_send_token_taken(event)) fail_reason = reviews_send_token_failure(event);
    else if (item->withdrawn != 0U) fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
    else (void)reviews_send_emit_call(out, book->last_call, item, SOURCES_OP_REPLY_REVIEW);
    reviews_send_end_token(event, fail_reason, out);
}

void reviews_send_on_token_answered(const ev_view *view, const ev_head *head,
                                    const outcall_answered *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t slot;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    slot = reviews_send_find_slot_go(book, event->go_seq);
    if (slot == REVIEWS_SEND_NO_SLOT) return;
    if (book->items[slot].token_step != REVIEWS_SEND_TOKEN_ASKED) return;
    reviews_send_judge_token(book, &book->items[slot], event, out);
}
