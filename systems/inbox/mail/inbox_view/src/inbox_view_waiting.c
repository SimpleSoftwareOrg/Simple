#include <string.h>

#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

enum { REPLY_TAG_NONE = 0, REPLY_TAG_RESOLVE = 1, REPLY_TAG_NOT_SUPPORTED = 2, REPLY_TAG_WINDOW_CLOSED = 3 };

static bool inbox_view_wait_less(int64_t left_utc, const uint8_t left_id[MAIL_ID_BYTES],
                                 int64_t right_utc, const uint8_t right_id[MAIL_ID_BYTES]) {
    if (left_utc != right_utc) return left_utc < right_utc;
    return memcmp(left_id, right_id, MAIL_ID_BYTES) < 0;
}

static bool inbox_view_thread_has_draft(const mail_replies_book *replies,
                                        const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &replies->replies[index];
        if (slot->state != MAIL_REPLY_STATE_DRAFTED || slot->swept != 0U) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

static uint8_t inbox_view_thread_reply_tag(const mail_replies_book *replies,
                                           const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t tag = REPLY_TAG_NONE;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &replies->replies[index];
        if (slot->swept != 0U || memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return REPLY_TAG_RESOLVE;
        if (slot->state == MAIL_REPLY_STATE_APPROVED) tag = REPLY_TAG_NOT_SUPPORTED;
        if (slot->state == MAIL_REPLY_STATE_FAILED && tag == REPLY_TAG_NONE &&
            slot->fail_reason == MAIL_REPLY_FAIL_WINDOW_CLOSED) tag = REPLY_TAG_WINDOW_CLOSED;
    }
    return tag;
}

static void inbox_view_fill_wait_item(const inbox_view_ctx *ctx, const mail_thread_slot *thread,
                                      const inbox_view_wait_span *span, inbox_view_wait_item *item) {
    const mail_reply_thread_slot *reply_thread = mail_replies_find_thread(ctx->replies, thread->thread_id);
    int64_t closes = 0;
    memset(item, 0, sizeof *item);
    memcpy(item->thread_id, thread->thread_id, MAIL_ID_BYTES);
    item->oldest_utc = span->oldest_utc;
    item->newest_utc = span->newest_utc;
    item->count = span->count;
    item->channel = thread->channel;
    if (mail_replies_window_closes_utc(ctx->replies, reply_thread, &closes)) {
        item->closes_utc = closes;
        item->has_close = 1U;
    }
    item->approval = inbox_view_thread_has_draft(ctx->replies, thread->thread_id) ? 1U : 0U;
    item->reply_tag = inbox_view_thread_reply_tag(ctx->replies, thread->thread_id);
    item->linked = thread->person_id != 0U ? 1U : 0U;
}

static bool inbox_view_consider_wait(const inbox_view_ctx *ctx, const mail_thread_slot *thread,
                                     const inbox_view_wait_cursor *cursor, inbox_view_wait_item *item) {
    inbox_view_wait_span span = {0};
    inbox_view_verdict_query query = {.messages = ctx->messages, .access = ctx->access, .caller = &ctx->caller,
                                      .thread_id = thread->thread_id, .now_utc = ctx->now_utc};
    if (thread->used == 0U) return false;
    if (inbox_view_thread_verdict_at(&query) != INBOX_VIEW_VISIBLE_ALLOWED) return false;
    if (!inbox_view_thread_waiting(ctx->messages, thread->thread_id, &span)) return false;
    if (cursor->has_prev && !inbox_view_wait_less(cursor->oldest_utc, cursor->thread_id,
                                                  span.oldest_utc, thread->thread_id)) {
        return false;
    }
    if (item->count != 0U && !inbox_view_wait_less(span.oldest_utc, thread->thread_id,
                                                   item->oldest_utc, item->thread_id)) {
        return false;
    }
    inbox_view_fill_wait_item(ctx, thread, &span, item);
    return true;
}

static bool inbox_view_next_waiting(const inbox_view_ctx *ctx, const inbox_view_wait_cursor *cursor,
                                    inbox_view_wait_item *item) {
    bool found = false;
    memset(item, 0, sizeof *item);
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (inbox_view_consider_wait(ctx, &ctx->messages->threads[index], cursor, item)) found = true;
    }
    return found;
}

static void inbox_view_put_wait_tag(inbox_view_writer *writer, const inbox_view_wait_item *item) {
    if (item->reply_tag == REPLY_TAG_RESOLVE) inbox_view_put_cstr(writer, " | action=inbox_reply_resolve");
    else if (item->reply_tag == REPLY_TAG_NOT_SUPPORTED) inbox_view_put_cstr(writer, " | status=not supported");
    else if (item->reply_tag == REPLY_TAG_WINDOW_CLOSED) inbox_view_put_cstr(writer, " | status=window closed");
    inbox_view_put_cstr(writer, "\n");
}

static void inbox_view_put_wait_row(inbox_view_writer *writer, const inbox_view_wait_item *item) {
    inbox_view_put_hex(writer, item->thread_id, MAIL_ID_BYTES);
    inbox_view_put_cstr(writer, " | ch=");
    inbox_view_put_u64(writer, item->channel);
    inbox_view_put_cstr(writer, " | count=");
    inbox_view_put_u64(writer, item->count);
    inbox_view_put_cstr(writer, " | newest=");
    inbox_view_put_i64(writer, item->newest_utc);
    inbox_view_put_cstr(writer, " | window=");
    if (item->has_close != 0U) inbox_view_put_i64(writer, item->closes_utc);
    else inbox_view_put_cstr(writer, "none");
    inbox_view_put_cstr(writer, " | approval=");
    inbox_view_put_cstr(writer, item->approval != 0U ? "yes" : "no");
    inbox_view_put_cstr(writer, " | linked=");
    inbox_view_put_cstr(writer, item->linked != 0U ? "yes" : "no");
    inbox_view_put_wait_tag(writer, item);
}

static void inbox_view_advance_wait(inbox_view_wait_cursor *cursor, const inbox_view_wait_item *item) {
    cursor->has_prev = true;
    cursor->oldest_utc = item->oldest_utc;
    memcpy(cursor->thread_id, item->thread_id, MAIL_ID_BYTES);
}

static bool inbox_view_put_wait_checked(inbox_view_writer *writer, const inbox_view_wait_item *item) {
    inbox_view_writer save = *writer;
    inbox_view_put_wait_row(writer, item);
    if (!writer->overflow) return true;
    *writer = save;
    writer->overflow = true;
    return false;
}

static uint32_t inbox_view_collect_waiting(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                           uint32_t offset, uint32_t *total_out) {
    inbox_view_wait_cursor cursor = {0};
    inbox_view_wait_item item;
    uint32_t total = 0;
    uint32_t shown = 0;
    while (inbox_view_next_waiting(ctx, &cursor, &item)) {
        inbox_view_advance_wait(&cursor, &item);
        total += 1U;
        if (total <= offset || writer->overflow) continue;
        if (inbox_view_put_wait_checked(writer, &item)) shown += 1U;
    }
    *total_out = total;
    return shown;
}

static uint32_t inbox_view_append_waiting_inline(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                                 uint32_t offset) {
    inbox_view_wait_cursor cursor = {0};
    inbox_view_wait_item item;
    uint32_t seen = 0;
    uint32_t shown = 0;
    while (shown < INBOX_VIEW_INLINE_ROWS && inbox_view_next_waiting(ctx, &cursor, &item)) {
        inbox_view_advance_wait(&cursor, &item);
        seen += 1U;
        if (seen <= offset) continue;
        if (!inbox_view_put_wait_checked(writer, &item)) break;
        shown += 1U;
    }
    return shown;
}

static uint32_t inbox_view_format_waiting_inline(const inbox_view_ctx *ctx, uint32_t offset,
                                                 uint32_t total, uint32_t *bytes_out) {
    inbox_view_writer writer;
    uint32_t shown;
    inbox_view_writer_init(&writer, ctx->scratch->blob, INBOX_VIEW_INLINE_BYTES);
    inbox_view_put_cstr(&writer, "waiting=");
    inbox_view_put_u64(&writer, total);
    inbox_view_put_cstr(&writer, "\n");
    shown = inbox_view_append_waiting_inline(ctx, &writer, offset);
    *bytes_out = writer.used;
    return shown;
}

void inbox_view_render_waiting(const inbox_view_ctx *ctx) {
    inbox_view_writer writer;
    uint32_t total = 0;
    uint32_t shown = 0;
    uint32_t inline_bytes = 0;
    uint16_t rows_u16 = 0;
    inbox_view_writer_init(&writer, ctx->scratch->blob, INBOX_VIEW_BLOB_CAP);
    shown = inbox_view_collect_waiting(ctx, &writer, ctx->answer->offset, &total);
    if (writer.overflow || shown > INBOX_VIEW_INLINE_ROWS || writer.used > INBOX_VIEW_INLINE_BYTES) {
        uint32_t remaining = total > ctx->answer->offset ? total - ctx->answer->offset : 0U;
        inbox_view_reply_blob(ctx, writer.used, shown, remaining);
        return;
    }
    shown = inbox_view_format_waiting_inline(ctx, ctx->answer->offset, total, &inline_bytes);
    (void)inbox_view_narrow_u16(shown, &rows_u16);
    inbox_view_reply_buf(ctx, ctx->scratch->blob, inline_bytes, rows_u16);
}
