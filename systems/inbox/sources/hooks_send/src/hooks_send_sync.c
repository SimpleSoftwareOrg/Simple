#include <string.h>

#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

static void hooks_send_emit_ended(ev_out *out, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES],
                                  uint8_t outcome, uint8_t reason) {
    sources_send_ended ended = {.outcome = outcome, .reason = reason};
    memcpy(ended.reply_id, reply_id, SOURCES_REPLY_ID_BYTES);
    hooks_send_emit_send_ended(out, &ended);
}

static bool hooks_send_emit_item_want(ev_out *out, uint32_t last_call,
                                      const hooks_send_item *item, uint32_t from_s) {
    hooks_send_arg arg;
    outcall_want want;
    clock_wake wake = {.after_s = 1U, .from_s = from_s};
    memset(&arg, 0, sizeof arg);
    arg.send_seq = item->send_seq;
    memcpy(arg.reply_id, item->reply_id, SOURCES_REPLY_ID_BYTES);
    memset(&want, 0, sizeof want);
    want.call = hooks_send_next_call(last_call);
    want.service = hooks_send_service_for(item->operation);
    want.operation = item->operation;
    want.budget_ms = HOOKS_SEND_BUDGET_MS;
    want.attempts_max = 1U;
    memcpy(want.arg, &arg, sizeof arg);
    if (!hooks_send_emit_want(out, &want)) return false;
    return hooks_send_emit_wake(out, &wake);
}

static bool hooks_send_emit_refusal(ev_out *out, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES], uint8_t refusal) {
    if (refusal == 0U) return false;
    hooks_send_emit_ended(out, reply_id, SOURCES_SEND_OUTCOME_FAILED, refusal);
    return true;
}

static uint8_t hooks_send_wanted_refusal(const hooks_send_book *book,
                                         const sources_send_wanted *event) {
    if (event->text_bytes > HOOKS_SEND_TEXT_MAX_BYTES) return SOURCES_SEND_FAIL_TOO_LONG;
    if (!hooks_send_valid_wanted(event)) return SOURCES_SEND_FAIL_NOT_SENT;
    if (hooks_send_find_free_slot(book) == HOOKS_SEND_NO_SLOT) return SOURCES_SEND_FAIL_NOT_SENT;
    return 0U;
}

void hooks_send_on_send_wanted(const ev_view *view, const ev_head *head,
                               const sources_send_wanted *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    hooks_send_item staged = {0};
    uint8_t refusal;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    if (!hooks_send_comment_channel(event->channel)) return;
    if (hooks_send_find_slot_reply(book, event->reply_id) != HOOKS_SEND_NO_SLOT) return;
    refusal = hooks_send_wanted_refusal(book, event);
    if (hooks_send_emit_refusal(out, event->reply_id, refusal)) return;
    if (hooks_send_has_active(book)) return;
    staged.send_seq = event->send_seq;
    memcpy(staged.reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    staged.operation = hooks_send_comment_operation(event->channel);
    (void)hooks_send_emit_item_want(out, book->last_call, &staged, 0U);
}

static uint8_t hooks_send_page_refusal(const hooks_send_book *book,
                                       const sources_send_wanted_page *event) {
    if (event->text_bytes > HOOKS_SEND_TEXT_MAX_BYTES) return SOURCES_SEND_FAIL_TOO_LONG;
    if (!hooks_send_valid_wanted_page(event)) return SOURCES_SEND_FAIL_NOT_SENT;
    if (hooks_send_find_free_slot(book) == HOOKS_SEND_NO_SLOT) return SOURCES_SEND_FAIL_NOT_SENT;
    return 0U;
}

void hooks_send_on_send_wanted_page(const ev_view *view, const ev_head *head,
                                    const sources_send_wanted_page *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    hooks_send_item staged = {0};
    uint8_t refusal;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    if (!hooks_send_message_channel(event->channel)) return;
    if (hooks_send_find_slot_reply(book, event->reply_id) != HOOKS_SEND_NO_SLOT) return;
    refusal = hooks_send_page_refusal(book, event);
    if (hooks_send_emit_refusal(out, event->reply_id, refusal)) return;
    if (hooks_send_has_active(book)) return;
    staged.send_seq = event->send_seq;
    memcpy(staged.reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    staged.operation = hooks_send_message_operation(event->channel);
    (void)hooks_send_emit_item_want(out, book->last_call, &staged, 0U);
}

void hooks_send_on_send_cancel(const ev_view *view, const ev_head *head,
                               const sources_send_cancel *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    uint32_t slot;
    uint8_t state;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    if (!hooks_send_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = hooks_send_find_slot_reply(book, event->reply_id);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    state = book->items[slot].state;
    if (state == HOOKS_SEND_SLOT_QUEUED || state == HOOKS_SEND_SLOT_RETRY_WAIT) {
        hooks_send_emit_ended(out, event->reply_id, SOURCES_SEND_OUTCOME_FAILED, SOURCES_SEND_FAIL_NOT_SENT);
    }
}

static uint32_t hooks_send_left_now(const hooks_send_book *book, const hooks_send_item *item,
                                    const clock_tick *event) {
    uint32_t delta = 0U;
    if (book->tick_seen == 0U) return item->left_s;
    if (event->at_s >= book->last_tick_s) delta = event->at_s - book->last_tick_s;
    return delta >= item->left_s ? 0U : item->left_s - delta;
}

static uint32_t hooks_send_pick_ready(const hooks_send_book *book, const clock_tick *event,
                                      uint32_t *out_min_wait) {
    uint32_t min_wait = UINT32_MAX;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        const hooks_send_item *item = &book->items[index];
        uint32_t wait;
        if (item->state == HOOKS_SEND_SLOT_QUEUED) return index;
        if (item->state != HOOKS_SEND_SLOT_RETRY_WAIT) continue;
        wait = hooks_send_left_now(book, item, event);
        if (wait == 0U) return index;
        if (wait < min_wait) min_wait = wait;
    }
    *out_min_wait = min_wait;
    return HOOKS_SEND_NO_SLOT;
}

void hooks_send_on_clock_tick(const ev_view *view, const ev_head *head,
                              const clock_tick *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    uint32_t min_wait = UINT32_MAX;
    uint32_t ready_slot;
    (void)head;
    if (book == NULL || event == NULL || out == NULL || hooks_send_has_active(book)) return;
    ready_slot = hooks_send_pick_ready(book, event, &min_wait);
    if (ready_slot != HOOKS_SEND_NO_SLOT) {
        (void)hooks_send_emit_item_want(out, book->last_call, &book->items[ready_slot], event->at_s);
        return;
    }
    if (min_wait != UINT32_MAX) {
        clock_wake wake = {.after_s = min_wait, .from_s = event->at_s};
        (void)hooks_send_emit_wake(out, &wake);
    }
}

static void hooks_send_fill_unknown(sources_send_ended *ended, const outcall_done *event,
                                    const hooks_send_done_arg *done_arg) {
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

static void hooks_send_classify_end(sources_send_ended *ended, const outcall_done *event,
                                    const hooks_send_done_arg *done_arg) {
    if (event->outcome == OUTCALL_OUTCOME_OK && done_arg->has_far_id != 0U &&
        !hooks_send_all_zero(done_arg->far_id_hash, SOURCES_HASH_BYTES)) {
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
        hooks_send_fill_unknown(ended, event, done_arg);
    }
}

static void hooks_send_finish_done(ev_out *out, const hooks_send_item *item,
                                   const outcall_done *event, int64_t now_utc) {
    hooks_send_done_arg done_arg;
    sources_send_ended ended = {.ended_utc = now_utc};
    memcpy(&done_arg, event->done_arg, sizeof done_arg);
    memcpy(ended.reply_id, item->reply_id, SOURCES_REPLY_ID_BYTES);
    ended.http_status = event->http_status <= OUTCALL_STATUS_MAX ? event->http_status : 0U;
    hooks_send_classify_end(&ended, event, &done_arg);
    hooks_send_emit_send_ended(out, &ended);
}

static bool hooks_send_other_waiting(const hooks_send_book *book, uint32_t skip_slot) {
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        uint8_t state = book->items[index].state;
        if (index == skip_slot) continue;
        if (state == HOOKS_SEND_SLOT_QUEUED || state == HOOKS_SEND_SLOT_RETRY_WAIT) return true;
    }
    return false;
}

static bool hooks_send_should_retry(const outcall_done *event, const hooks_send_item *item) {
    if (event->outcome != OUTCALL_OUTCOME_LIMITED || event->retry_after_s == 0U) return false;
    return item->attempts < HOOKS_SEND_MAX_ATTEMPTS;
}

void hooks_send_on_outcall_done(const ev_view *view, const ev_head *head,
                                const outcall_done *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    uint32_t slot;
    clock_wake wake = {.after_s = 1U};
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    slot = hooks_send_find_slot_call(book, event->call);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    if (hooks_send_service_for(book->items[slot].operation) != event->service) return;
    wake.from_s = book->tick_seen != 0U ? book->last_tick_s : 0U;
    if (hooks_send_should_retry(event, &book->items[slot])) {
        wake.after_s = hooks_send_clamp_retry(event->retry_after_s, 0U);
        (void)hooks_send_emit_wake(out, &wake);
        return;
    }
    hooks_send_finish_done(out, &book->items[slot], event, hooks_send_time_seconds(head->time_us));
    if (hooks_send_other_waiting(book, slot)) (void)hooks_send_emit_wake(out, &wake);
}

void hooks_send_on_started(const ev_view *view, const ev_head *head,
                           const ev_started *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    (void)head;
    (void)event;
    if (book == NULL || out == NULL) return;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == HOOKS_SEND_SLOT_EMPTY) continue;
        hooks_send_emit_ended(out, book->items[index].reply_id, SOURCES_SEND_OUTCOME_UNKNOWN,
                              SOURCES_SEND_UNK_RESTART);
    }
}
