#include <string.h>

#include "systems/inbox/mail/mail_actor/src/mail_actor_internal.h"

typedef struct mail_actor_ctx {
    const ev_view *view;
    const mail_actor_book *book;
    const mail_messages_book *messages;
    const mail_replies_book *replies;
    const inbox_view_access_book *access;
    ev_out *out;
    int64_t now_utc;
} mail_actor_ctx;

static bool mail_actor_load_ctx(const ev_view *view, const ev_head *head, ev_out *out, mail_actor_ctx *ctx) {
    ctx->view = view;
    ctx->book = mail_actor_read_book(view);
    ctx->messages = mail_actor_read_messages(view);
    ctx->replies = mail_actor_read_replies(view);
    ctx->access = mail_actor_read_access(view);
    ctx->out = out;
    ctx->now_utc = head != NULL ? mail_actor_time_seconds(head->time_us) : 0;
    return ctx->book != NULL && ctx->messages != NULL && ctx->replies != NULL && ctx->access != NULL && out != NULL;
}

static void mail_actor_refuse(const mail_actor_ctx *ctx, const uint8_t reply_id[MAIL_ID_BYTES],
                              uint8_t reason, bool fail_reply) {
    mail_send_refused refused;
    memset(&refused, 0, sizeof refused);
    memcpy(refused.reply_id, reply_id, MAIL_ID_BYTES);
    refused.detail_utc = ctx->now_utc;
    refused.reason = reason;
    (void)mail_actor_emit_send_refused(ctx->out, &refused);
    if (fail_reply) {
        mail_reply_failed failed;
        memset(&failed, 0, sizeof failed);
        memcpy(failed.reply_id, reply_id, MAIL_ID_BYTES);
        failed.failed_utc = ctx->now_utc;
        failed.reason = MAIL_REPLY_FAIL_NOT_SENT;
        (void)mail_actor_emit_reply_failed(ctx->out, &failed);
    }
}

static bool mail_actor_ready_matches(const mail_reply_slot *slot, const mail_reply_ready *ready) {
    if (ready->channel != slot->channel || ready->revision != slot->revision) return false;
    if (ready->text_bytes != slot->text_bytes || ready->approved_by != slot->approved_by) return false;
    if (memcmp(ready->thread_id, slot->thread_id, MAIL_ID_BYTES) != 0) return false;
    if (memcmp(ready->recipient_mark_hash, slot->recipient_mark_hash, MAIL_HASH_BYTES) != 0) return false;
    if (memcmp(ready->text_hash, slot->text_hash, MAIL_HASH_BYTES) != 0) return false;
    return memcmp(ready->text_hash, slot->approved_hash, MAIL_HASH_BYTES) == 0;
}

static uint8_t mail_actor_check_approval(const mail_reply_slot *slot, const mail_reply_ready *ready) {
    if (slot == NULL) return MAIL_ACTOR_REFUSE_NOT_FOUND;
    if (slot->swept != 0U) return MAIL_ACTOR_REFUSE_SWEPT;
    if (slot->state != MAIL_REPLY_STATE_APPROVED) return MAIL_ACTOR_REFUSE_NOT_APPROVED;
    if (!mail_actor_all_zero(ready->reserved, sizeof ready->reserved)) return MAIL_ACTOR_REFUSE_HASH_MISMATCH;
    if (!mail_actor_ready_matches(slot, ready)) return MAIL_ACTOR_REFUSE_HASH_MISMATCH;
    if (slot->disclosure != slot->model_drafted || ready->disclosure != slot->disclosure) {
        return MAIL_ACTOR_REFUSE_DISCLOSURE;
    }
    if (slot->model_drafted != 0U && slot->disclosure_version == 0U) return MAIL_ACTOR_REFUSE_DISCLOSURE;
    return 0U;
}

static bool mail_actor_channel_is_message(uint8_t channel) {
    return channel == MAIL_ACTOR_CHANNEL_PAGE_MESSAGE ||
           channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_MESSAGE;
}

static uint32_t mail_actor_recipient_max(uint8_t channel) {
    if (channel == MAIL_ACTOR_CHANNEL_REVIEWS || channel == MAIL_ACTOR_CHANNEL_PAGE_COMMENT ||
        channel == MAIL_ACTOR_CHANNEL_PAGE_MESSAGE || channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_COMMENT ||
        channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_MESSAGE) {
        return MAIL_ACTOR_REVIEW_NAME_MAX;
    }
    return MAIL_ACTOR_TELEGRAM_CHAT_MAX;
}

static uint8_t mail_actor_check_recipient(const mail_actor_ctx *ctx, const mail_reply_ready *ready,
                                          const mail_actor_recipient **out_rec) {
    const mail_actor_recipient *rec = mail_actor_find_recipient(ctx->book, ready->thread_id);
    if (rec == NULL || rec->channel != ready->channel) return MAIL_ACTOR_REFUSE_NO_RECIPIENT;
    if (rec->blob_bytes == 0U || rec->blob_bytes > mail_actor_recipient_max(ready->channel)) {
        return MAIL_ACTOR_REFUSE_BAD_LENGTH;
    }
    if (mail_actor_all_zero(rec->blob_hash, MAIL_HASH_BYTES)) return MAIL_ACTOR_REFUSE_NO_RECIPIENT;
    if (memcmp(rec->recipient_mark_hash, ready->recipient_mark_hash, MAIL_HASH_BYTES) != 0) {
        return MAIL_ACTOR_REFUSE_NO_RECIPIENT;
    }
    *out_rec = rec;
    return 0U;
}

static uint8_t mail_actor_check_thread_state(const mail_actor_ctx *ctx, const mail_reply_ready *ready) {
    if (inbox_view_thread_erased(ctx->access, ready->thread_id)) return MAIL_ACTOR_REFUSE_THREAD_ERASED;
    if (!mail_actor_thread_live(ctx->messages, ready->thread_id)) return MAIL_ACTOR_REFUSE_THREAD_GONE;
    return 0U;
}

static uint8_t mail_actor_check_send(const mail_actor_ctx *ctx, const mail_reply_ready *ready,
                                     const mail_actor_recipient **out_rec, bool *out_fail_reply) {
    *out_fail_reply = false;
    if (ready->text_bytes == 0U || ready->text_bytes > MAIL_ACTOR_TELEGRAM_TEXT_MAX) {
        *out_fail_reply = true;
        return MAIL_ACTOR_REFUSE_BAD_LENGTH;
    }
    if (mail_actor_flight_for_thread(ctx->book, ready->thread_id) != NULL ||
        mail_replies_in_flight(ctx->replies, ready->thread_id) != NULL) {
        return MAIL_ACTOR_REFUSE_IN_FLIGHT;
    }
    if (mail_actor_free_flight(ctx->book) == MAIL_ACTOR_NO_SLOT || ctx->book->next_seq == UINT64_MAX) {
        *out_fail_reply = true;
        return MAIL_ACTOR_REFUSE_IN_FLIGHT;
    }
    *out_fail_reply = true;
    return mail_actor_check_recipient(ctx, ready, out_rec);
}

static void mail_actor_fill_wanted(mail_send_wanted *wanted, const mail_actor_ctx *ctx,
                                   const mail_reply_ready *ready, const mail_actor_recipient *rec) {
    memset(wanted, 0, sizeof *wanted);
    wanted->send_seq = ctx->book->next_seq + 1U;
    memcpy(wanted->reply_id, ready->reply_id, MAIL_ID_BYTES);
    memcpy(wanted->thread_id, ready->thread_id, MAIL_ID_BYTES);
    memcpy(wanted->recipient_blob_hash, rec->blob_hash, MAIL_HASH_BYTES);
    memcpy(wanted->text_hash, ready->text_hash, MAIL_HASH_BYTES);
    memcpy(wanted->recipient_mark_hash, ready->recipient_mark_hash, MAIL_HASH_BYTES);
    wanted->revision = ready->revision;
    wanted->text_bytes = ready->text_bytes;
    wanted->recipient_blob_bytes = rec->blob_bytes;
    wanted->approved_by = ready->approved_by;
    wanted->channel = ready->channel;
    wanted->disclosure = ready->disclosure;
}

static bool mail_actor_window_closes(const mail_actor_ctx *ctx, const uint8_t thread_id[MAIL_ID_BYTES],
                                     int64_t *out_closes) {
    const mail_reply_thread_slot *thread = mail_replies_find_thread(ctx->replies, thread_id);
    if (!mail_replies_window_closes_utc(ctx->replies, thread, out_closes)) {
        *out_closes = 0;
        return false;
    }
    return true;
}

static bool mail_actor_window_closed_at(const mail_actor_ctx *ctx, const uint8_t thread_id[MAIL_ID_BYTES],
                                        int64_t now_utc) {
    int64_t closes = 0;
    if (!mail_actor_window_closes(ctx, thread_id, &closes)) return false;
    return closes > 0 && now_utc >= closes;
}

static void mail_actor_fill_wanted_page(mail_send_wanted_page *page, const mail_send_wanted *wanted,
                                        int64_t closes) {
    memset(page, 0, sizeof *page);
    memcpy(page, wanted, offsetof(mail_send_wanted_page, window_closes_utc));
    page->window_closes_utc = closes;
    memcpy(&page->revision, &wanted->revision,
           sizeof(mail_send_wanted) - offsetof(mail_send_wanted, revision));
}

static bool mail_actor_channel_uses_long(uint8_t channel) {
    return channel == MAIL_ACTOR_CHANNEL_REVIEWS || channel == MAIL_ACTOR_CHANNEL_PAGE_COMMENT ||
           channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_COMMENT;
}

static void mail_actor_emit_wanted(const mail_actor_ctx *ctx, const mail_reply_ready *ready,
                                   const mail_actor_recipient *rec) {
    mail_send_wanted wanted;
    mail_actor_fill_wanted(&wanted, ctx, ready, rec);
    if (mail_actor_channel_uses_long(ready->channel)) {
        (void)mail_actor_emit_send_wanted_long(ctx->out, &wanted);
        return;
    }
    if (mail_actor_channel_is_message(ready->channel)) {
        mail_send_wanted_page page;
        int64_t closes = 0;
        (void)mail_actor_window_closes(ctx, ready->thread_id, &closes);
        mail_actor_fill_wanted_page(&page, &wanted, closes);
        (void)mail_actor_emit_send_wanted_page(ctx->out, &page);
        return;
    }
    (void)mail_actor_emit_send_wanted(ctx->out, &wanted);
}

static void mail_actor_emit_failed_window_closed(const mail_actor_ctx *ctx,
                                                 const uint8_t reply_id[MAIL_ID_BYTES], int64_t when_utc) {
    mail_reply_failed failed;
    memset(&failed, 0, sizeof failed);
    memcpy(failed.reply_id, reply_id, MAIL_ID_BYTES);
    failed.failed_utc = when_utc;
    failed.reason = MAIL_REPLY_FAIL_WINDOW_CLOSED;
    (void)mail_actor_emit_reply_failed_window_closed(ctx->out, &failed);
}

static void mail_actor_emit_unsupported(const mail_actor_ctx *ctx, const mail_reply_ready *ready) {
    mail_reply_unsupported notice;
    memset(&notice, 0, sizeof notice);
    memcpy(notice.reply_id, ready->reply_id, MAIL_ID_BYTES);
    notice.detail_utc = ctx->now_utc;
    notice.channel = ready->channel;
    (void)mail_actor_emit_reply_unsupported(ctx->out, &notice);
}

static bool mail_actor_handle_precheck(const mail_actor_ctx *ctx, const mail_reply_ready *event) {
    const mail_reply_slot *slot = mail_replies_find(ctx->replies, event->reply_id);
    uint8_t problem = mail_actor_check_approval(slot, event);
    bool fail_reply;
    if (problem == 0U) problem = mail_actor_check_thread_state(ctx, event);
    if (problem == 0U) return true;
    fail_reply = problem == MAIL_ACTOR_REFUSE_THREAD_ERASED || problem == MAIL_ACTOR_REFUSE_THREAD_GONE;
    mail_actor_refuse(ctx, event->reply_id, problem, fail_reply);
    return false;
}

static bool mail_actor_channel_supported(uint8_t channel) {
    return channel == MAIL_ACTOR_CHANNEL_TELEGRAM || channel == MAIL_ACTOR_CHANNEL_REVIEWS ||
           channel == MAIL_ACTOR_CHANNEL_PAGE_COMMENT || channel == MAIL_ACTOR_CHANNEL_PAGE_MESSAGE ||
           channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_COMMENT || channel == MAIL_ACTOR_CHANNEL_INSTAGRAM_MESSAGE;
}

void mail_actor_on_reply_ready(const ev_view *view, const ev_head *head,
                               const mail_reply_ready *event, ev_out *out) {
    mail_actor_ctx ctx;
    const mail_actor_recipient *rec = NULL;
    bool fail_reply = false;
    uint8_t problem;
    if (event == NULL || !mail_actor_load_ctx(view, head, out, &ctx)) return;
    if (!mail_actor_handle_precheck(&ctx, event)) return;
    if (!mail_actor_channel_supported(event->channel)) {
        mail_actor_emit_unsupported(&ctx, event);
        return;
    }
    if (mail_actor_channel_is_message(event->channel) &&
        mail_actor_window_closed_at(&ctx, event->thread_id, ctx.now_utc)) {
        mail_actor_emit_failed_window_closed(&ctx, event->reply_id, ctx.now_utc);
        return;
    }
    problem = mail_actor_check_send(&ctx, event, &rec, &fail_reply);
    if (problem != 0U) mail_actor_refuse(&ctx, event->reply_id, problem, fail_reply);
    else mail_actor_emit_wanted(&ctx, event, rec);
}

static void mail_actor_emit_unknown(const mail_actor_ctx *ctx, const uint8_t reply_id[MAIL_ID_BYTES],
                                    int64_t when_utc, uint8_t reason) {
    mail_reply_unknown fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    fact.unknown_utc = when_utc;
    fact.reason = reason;
    (void)mail_actor_emit_reply_unknown(ctx->out, &fact);
}

static void mail_actor_emit_sent_event(const mail_actor_ctx *ctx, const mail_send_ended *event, int64_t when_utc) {
    mail_reply_sent sent;
    memset(&sent, 0, sizeof sent);
    memcpy(sent.reply_id, event->reply_id, MAIL_ID_BYTES);
    memcpy(sent.far_id_hash, event->far_id_hash, MAIL_HASH_BYTES);
    sent.sent_utc = when_utc;
    (void)mail_actor_emit_reply_sent(ctx->out, &sent);
}

static void mail_actor_emit_failed_event(const mail_actor_ctx *ctx, const mail_send_ended *event, int64_t when_utc) {
    mail_reply_failed failed;
    memset(&failed, 0, sizeof failed);
    memcpy(failed.reply_id, event->reply_id, MAIL_ID_BYTES);
    failed.failed_utc = when_utc;
    failed.reason = event->reason;
    if (event->reason == MAIL_REPLY_FAIL_TOO_LONG) (void)mail_actor_emit_reply_failed_too_long(ctx->out, &failed);
    else (void)mail_actor_emit_reply_failed(ctx->out, &failed);
}

static bool mail_actor_failed_by_window(const mail_actor_ctx *ctx, const mail_send_ended *event,
                                        const mail_reply_slot *slot) {
    if (slot == NULL || !mail_actor_channel_is_message(slot->channel)) return false;
    if (event->outcome != MAIL_SEND_OUTCOME_FAILED || event->reason != MAIL_REPLY_FAIL_NOT_SENT) return false;
    if (event->http_status != 0U) return false;
    return mail_actor_window_closed_at(ctx, slot->thread_id, ctx->now_utc);
}

static void mail_actor_finish_failed(const mail_actor_ctx *ctx, const mail_send_ended *event,
                                     const mail_reply_slot *slot, int64_t when_utc) {
    if (mail_actor_failed_by_window(ctx, event, slot)) {
        mail_actor_emit_failed_window_closed(ctx, event->reply_id, when_utc);
        return;
    }
    mail_actor_emit_failed_event(ctx, event, when_utc);
}

static void mail_actor_finish_unknown(const mail_actor_ctx *ctx, const mail_send_ended *event,
                                      int64_t when_utc) {
    bool valid_unk = event->outcome == MAIL_SEND_OUTCOME_UNKNOWN &&
                     event->reason >= MAIL_REPLY_UNK_RESTART && event->reason <= MAIL_REPLY_UNK_LEASE;
    uint8_t unk_reason = MAIL_REPLY_UNK_BAD_ANSWER;
    if (valid_unk) unk_reason = event->reason;
    mail_actor_emit_unknown(ctx, event->reply_id, when_utc, unk_reason);
}

static void mail_actor_finish_outcome(const mail_actor_ctx *ctx, const mail_send_ended *event,
                                      const mail_reply_slot *slot) {
    int64_t when_utc = event->ended_utc > 0 ? event->ended_utc : ctx->now_utc;
    if (event->outcome == MAIL_SEND_OUTCOME_SENT && !mail_actor_all_zero(event->far_id_hash, MAIL_HASH_BYTES)) {
        mail_actor_emit_sent_event(ctx, event, when_utc);
        return;
    }
    if (event->outcome == MAIL_SEND_OUTCOME_FAILED && event->reason >= MAIL_REPLY_FAIL_REFUSED &&
        event->reason <= MAIL_REPLY_FAIL_TOO_LONG) {
        mail_actor_finish_failed(ctx, event, slot, when_utc);
        return;
    }
    mail_actor_finish_unknown(ctx, event, when_utc);
}

void mail_actor_on_send_ended(const ev_view *view, const ev_head *head,
                              const mail_send_ended *event, ev_out *out) {
    mail_actor_ctx ctx;
    const mail_reply_slot *slot;
    if (event == NULL || !mail_actor_load_ctx(view, head, out, &ctx)) return;
    if (!mail_actor_all_zero(event->reserved, sizeof event->reserved)) return;
    if (mail_actor_find_flight(ctx.book, event->reply_id) == NULL) return;
    slot = mail_replies_find(ctx.replies, event->reply_id);
    if (slot == NULL || slot->state != MAIL_REPLY_STATE_READY) return;
    mail_actor_finish_outcome(&ctx, event, slot);
}

static void mail_actor_cancel_reply(const ev_view *view, const uint8_t reply_id[MAIL_ID_BYTES],
                                    uint8_t reason, ev_out *out) {
    const mail_actor_book *book = mail_actor_read_book(view);
    mail_send_cancel cancel;
    if (book == NULL || reply_id == NULL || out == NULL) return;
    if (mail_actor_find_flight(book, reply_id) == NULL) return;
    memset(&cancel, 0, sizeof cancel);
    memcpy(cancel.reply_id, reply_id, MAIL_ID_BYTES);
    cancel.reason = reason;
    (void)mail_actor_emit_send_cancel(out, &cancel);
}

void mail_actor_on_reply_withdrawn(const ev_view *view, const ev_head *head,
                                   const mail_reply_withdrawn *event, ev_out *out) {
    (void)head;
    if (event == NULL) return;
    mail_actor_cancel_reply(view, event->reply_id, MAIL_CANCEL_WITHDRAWN, out);
}

void mail_actor_on_reply_edited(const ev_view *view, const ev_head *head,
                                const mail_reply_revised *event, ev_out *out) {
    (void)head;
    if (event == NULL) return;
    mail_actor_cancel_reply(view, event->reply_id, MAIL_CANCEL_EDITED, out);
}

void mail_actor_on_reply_rewritten(const ev_view *view, const ev_head *head,
                                   const mail_reply_revised *event, ev_out *out) {
    (void)head;
    if (event == NULL) return;
    mail_actor_cancel_reply(view, event->reply_id, MAIL_CANCEL_EDITED, out);
}

void mail_actor_on_thread_erased(const ev_view *view, const ev_head *head,
                                 const mail_thread_erased *event, ev_out *out) {
    const mail_actor_book *book = mail_actor_read_book(view);
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        const mail_actor_flight *flight = &book->flights[index];
        mail_send_cancel cancel;
        if (flight->used == 0U) continue;
        if (memcmp(flight->thread_id, event->thread_id, MAIL_ID_BYTES) != 0) continue;
        memset(&cancel, 0, sizeof cancel);
        memcpy(cancel.reply_id, flight->reply_id, MAIL_ID_BYTES);
        cancel.reason = MAIL_CANCEL_ERASED;
        (void)mail_actor_emit_send_cancel(out, &cancel);
    }
}

void mail_actor_on_started(const ev_view *view, const ev_head *head,
                           const ev_started *event, ev_out *out) {
    mail_actor_ctx ctx;
    (void)event;
    if (!mail_actor_load_ctx(view, head, out, &ctx)) return;
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        const mail_actor_flight *flight = &ctx.book->flights[index];
        if (flight->used == 0U) continue;
        mail_actor_emit_unknown(&ctx, flight->reply_id, ctx.now_utc, MAIL_REPLY_UNK_RESTART);
    }
}
