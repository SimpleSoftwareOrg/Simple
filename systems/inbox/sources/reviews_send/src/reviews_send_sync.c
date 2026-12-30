#include <string.h>

#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

static void reviews_send_emit_ended(ev_out *out, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES],
                                    uint8_t outcome, uint8_t reason) {
    sources_send_ended ended = {.outcome = outcome, .reason = reason};
    memcpy(ended.reply_id, reply_id, SOURCES_REPLY_ID_BYTES);
    reviews_send_emit_send_ended(out, &ended);
}

bool reviews_send_emit_call(ev_out *out, uint32_t last_call, const reviews_send_item *item, uint16_t operation) {
    reviews_send_arg arg;
    outcall_want want;
    memset(&arg, 0, sizeof arg);
    arg.send_seq = item->send_seq;
    memcpy(arg.reply_id, item->reply_id, SOURCES_REPLY_ID_BYTES);
    memset(&want, 0, sizeof want);
    want.call = reviews_send_next_call(last_call);
    want.service = SOURCES_SERVICE_REVIEWS_SEND;
    want.operation = operation;
    want.budget_ms = REVIEWS_SEND_BUDGET_MS;
    want.attempts_max = 1U;
    memcpy(want.arg, &arg, sizeof arg);
    return reviews_send_emit_want(out, &want);
}

static bool reviews_send_emit_item_want(ev_out *out, uint32_t last_call,
                                        const reviews_send_item *item, uint32_t from_s) {
    clock_wake wake = {.after_s = 1U, .from_s = from_s};
    if (!reviews_send_emit_call(out, last_call, item, SOURCES_OP_REPLY_REVIEW)) return false;
    return reviews_send_emit_wake(out, &wake);
}

static uint8_t reviews_send_wanted_refusal(const reviews_send_book *book,
                                           const sources_send_wanted *event) {
    if (event->text_bytes > REVIEWS_SEND_TEXT_MAX_BYTES) return SOURCES_SEND_FAIL_TOO_LONG;
    if (!reviews_send_valid_wanted(event)) return SOURCES_SEND_FAIL_NOT_SENT;
    if (reviews_send_find_free_slot(book) == REVIEWS_SEND_NO_SLOT) return SOURCES_SEND_FAIL_NOT_SENT;
    return 0U;
}

void reviews_send_on_send_wanted(const ev_view *view, const ev_head *head,
                                 const sources_send_wanted *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    reviews_send_item staged;
    uint8_t refusal;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    if (event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (reviews_send_find_slot_reply(book, event->reply_id) != REVIEWS_SEND_NO_SLOT) return;
    refusal = reviews_send_wanted_refusal(book, event);
    if (refusal != 0U) {
        reviews_send_emit_ended(out, event->reply_id, SOURCES_SEND_OUTCOME_FAILED, refusal);
        return;
    }
    if (reviews_send_has_active(book)) return;
    memset(&staged, 0, sizeof staged);
    staged.send_seq = event->send_seq;
    memcpy(staged.reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    (void)reviews_send_emit_item_want(out, book->last_call, &staged, 0U);
}

void reviews_send_on_send_cancel(const ev_view *view, const ev_head *head,
                                 const sources_send_cancel *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t slot;
    uint8_t state;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    if (!reviews_send_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = reviews_send_find_slot_reply(book, event->reply_id);
    if (slot == REVIEWS_SEND_NO_SLOT) return;
    state = book->items[slot].state;
    if (state == REVIEWS_SEND_SLOT_QUEUED || state == REVIEWS_SEND_SLOT_RETRY_WAIT) {
        reviews_send_emit_ended(out, event->reply_id, SOURCES_SEND_OUTCOME_FAILED, SOURCES_SEND_FAIL_NOT_SENT);
    }
}

static uint32_t reviews_send_left_now(const reviews_send_book *book, const reviews_send_item *item,
                                      const clock_tick *event) {
    uint32_t delta = 0U;
    if (book->tick_seen == 0U) return item->left_s;
    if (event->at_s >= book->last_tick_s) delta = event->at_s - book->last_tick_s;
    return delta >= item->left_s ? 0U : item->left_s - delta;
}

static uint32_t reviews_send_pick_ready(const reviews_send_book *book, const clock_tick *event,
                                        uint32_t *out_min_wait) {
    uint32_t min_wait = UINT32_MAX;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        const reviews_send_item *item = &book->items[index];
        uint32_t wait;
        if (item->state == REVIEWS_SEND_SLOT_QUEUED) return index;
        if (item->state != REVIEWS_SEND_SLOT_RETRY_WAIT) continue;
        wait = reviews_send_left_now(book, item, event);
        if (wait == 0U) return index;
        if (wait < min_wait) min_wait = wait;
    }
    *out_min_wait = min_wait;
    return REVIEWS_SEND_NO_SLOT;
}

void reviews_send_on_clock_tick(const ev_view *view, const ev_head *head,
                                const clock_tick *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t min_wait = UINT32_MAX;
    uint32_t ready_slot;
    (void)head;
    if (book == NULL || event == NULL || out == NULL || reviews_send_has_active(book)) return;
    ready_slot = reviews_send_pick_ready(book, event, &min_wait);
    if (ready_slot != REVIEWS_SEND_NO_SLOT) {
        (void)reviews_send_emit_item_want(out, book->last_call, &book->items[ready_slot], event->at_s);
        return;
    }
    if (min_wait != UINT32_MAX) {
        clock_wake wake = {.after_s = min_wait, .from_s = event->at_s};
        (void)reviews_send_emit_wake(out, &wake);
    }
}

static void reviews_send_fill_unknown(sources_send_ended *ended, const outcall_done *event,
                                      const reviews_send_done_arg *done_arg) {
    ended->outcome = SOURCES_SEND_OUTCOME_UNKNOWN;
    if (event->outcome == OUTCALL_OUTCOME_LOST) {
        ended->reason = SOURCES_SEND_UNK_LOST;
    } else if (done_arg->unk_reason >= SOURCES_SEND_UNK_RESTART &&
               done_arg->unk_reason <= SOURCES_SEND_UNK_LEASE) {
        ended->reason = done_arg->unk_reason;
    } else {
        ended->reason = SOURCES_SEND_UNK_BAD_ANSWER;
    }
}

static void reviews_send_classify_end(sources_send_ended *ended, const outcall_done *event,
                                      const reviews_send_done_arg *done_arg) {
    if (event->outcome == OUTCALL_OUTCOME_OK && done_arg->has_far_id != 0U &&
        !reviews_send_all_zero(done_arg->far_id_hash, SOURCES_HASH_BYTES)) {
        memcpy(ended->far_id_hash, done_arg->far_id_hash, SOURCES_HASH_BYTES);
        ended->outcome = SOURCES_SEND_OUTCOME_SENT;
    } else if (done_arg->fail_reason >= SOURCES_SEND_FAIL_REFUSED &&
               done_arg->fail_reason <= SOURCES_SEND_FAIL_TOO_LONG) {
        ended->outcome = SOURCES_SEND_OUTCOME_FAILED;
        ended->reason = done_arg->fail_reason;
    } else if (event->outcome == OUTCALL_OUTCOME_LIMITED && event->attempts == 0U) {
        ended->outcome = SOURCES_SEND_OUTCOME_FAILED;
        ended->reason = SOURCES_SEND_FAIL_NOT_SENT;
    } else {
        reviews_send_fill_unknown(ended, event, done_arg);
    }
}

static void reviews_send_finish_done(ev_out *out, const reviews_send_item *item,
                                     const outcall_done *event, int64_t now_utc) {
    reviews_send_done_arg done_arg;
    sources_send_ended ended = {.ended_utc = now_utc};
    memcpy(&done_arg, event->done_arg, sizeof done_arg);
    if (item->token_step == REVIEWS_SEND_TOKEN_ASKED && done_arg.fail_reason == 0U) {
        done_arg.fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
    }
    memcpy(ended.reply_id, item->reply_id, SOURCES_REPLY_ID_BYTES);
    ended.http_status = event->http_status <= OUTCALL_STATUS_MAX ? event->http_status : 0U;
    reviews_send_classify_end(&ended, event, &done_arg);
    reviews_send_emit_send_ended(out, &ended);
}

static bool reviews_send_other_waiting(const reviews_send_book *book, uint32_t skip_slot) {
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        uint8_t state = book->items[index].state;
        if (index == skip_slot) continue;
        if (state == REVIEWS_SEND_SLOT_QUEUED || state == REVIEWS_SEND_SLOT_RETRY_WAIT) return true;
    }
    return false;
}

void reviews_send_on_outcall_done(const ev_view *view, const ev_head *head,
                                  const outcall_done *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t slot;
    clock_wake wake = {.after_s = 1U};
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    if (event->service != SOURCES_SERVICE_REVIEWS_SEND) return;
    slot = reviews_send_find_slot_call(book, event->call);
    if (slot == REVIEWS_SEND_NO_SLOT) return;
    wake.from_s = book->tick_seen != 0U ? book->last_tick_s : 0U;
    if (reviews_send_should_retry(&book->items[slot], event)) {
        wake.after_s = reviews_send_clamp_retry(event->retry_after_s, 0U);
        (void)reviews_send_emit_wake(out, &wake);
        return;
    }
    reviews_send_finish_done(out, &book->items[slot], event, reviews_send_time_seconds(head->time_us));
    if (reviews_send_other_waiting(book, slot)) (void)reviews_send_emit_wake(out, &wake);
}

void reviews_send_on_started(const ev_view *view, const ev_head *head,
                             const ev_started *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    (void)head;
    (void)event;
    if (book == NULL || out == NULL) return;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == REVIEWS_SEND_SLOT_EMPTY) continue;
        reviews_send_emit_ended(out, book->items[index].reply_id, SOURCES_SEND_OUTCOME_UNKNOWN,
                                SOURCES_SEND_UNK_RESTART);
    }
}
