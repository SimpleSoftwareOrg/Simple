#include <string.h>

#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

static const char *const inbox_view_msg_states[] = {
    "empty", "new", "seen", "answered", "dropped", "removed"};

static const char *const inbox_view_reply_states[] = {
    "empty", "drafted", "approved", "ready", "sent", "failed", "unknown", "withdrawn"};

static const char *const inbox_view_fates[] = {"unknown", "present", "removed"};

static bool inbox_view_msg_less(int64_t left_utc, const uint8_t left_id[MAIL_ID_BYTES],
                                int64_t right_utc, const uint8_t right_id[MAIL_ID_BYTES]) {
    if (left_utc != right_utc) return left_utc < right_utc;
    return memcmp(left_id, right_id, MAIL_ID_BYTES) < 0;
}

static const mail_message_slot *inbox_view_next_msg(const mail_messages_book *messages,
                                                    const uint8_t thread_id[MAIL_ID_BYTES],
                                                    const inbox_view_msg_cursor *cursor) {
    const mail_message_slot *best = NULL;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &messages->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        if (cursor->has_prev && !inbox_view_msg_less(cursor->received_utc, cursor->message_id,
                                                     slot->received_utc, slot->message_id)) {
            continue;
        }
        if (best != NULL && !inbox_view_msg_less(slot->received_utc, slot->message_id,
                                                 best->received_utc, best->message_id)) {
            continue;
        }
        best = slot;
    }
    return best;
}

static const mail_reply_slot *inbox_view_next_reply(const mail_replies_book *replies,
                                                    const uint8_t thread_id[MAIL_ID_BYTES],
                                                    const inbox_view_reply_cursor *cursor) {
    const mail_reply_slot *best = NULL;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &replies->replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        if (cursor->has_prev && !inbox_view_msg_less(cursor->created_utc, cursor->reply_id,
                                                     slot->created_utc, slot->reply_id)) {
            continue;
        }
        if (best != NULL && !inbox_view_msg_less(slot->created_utc, slot->reply_id,
                                                 best->created_utc, best->reply_id)) {
            continue;
        }
        best = slot;
    }
    return best;
}

static void inbox_view_put_msg_ref(inbox_view_writer *writer, const mail_messages_book *messages,
                                   const mail_message_slot *slot) {
    uint32_t fate = MAIL_FATE_REMOVED;
    if (slot->state != MAIL_STATE_REMOVED) {
        fate = mail_messages_blob_fate(messages, slot->text_hash);
        if (fate > MAIL_FATE_REMOVED) fate = MAIL_FATE_UNKNOWN;
    }
    inbox_view_put_cstr(writer, " | fate=");
    inbox_view_put_cstr(writer, inbox_view_fates[fate]);
    inbox_view_put_cstr(writer, " | blob=");
    if (slot->state == MAIL_STATE_REMOVED || fate == MAIL_FATE_REMOVED) {
        inbox_view_put_cstr(writer, "none\n");
        return;
    }
    inbox_view_put_hex(writer, slot->text_hash, MAIL_HASH_BYTES);
    inbox_view_put_cstr(writer, ":");
    inbox_view_put_u64(writer, slot->text_bytes);
    inbox_view_put_cstr(writer, "\n");
}

static void inbox_view_put_msg_row(inbox_view_writer *writer, const mail_messages_book *messages,
                                   const mail_message_slot *slot) {
    const char *state_name = slot->state <= MAIL_STATE_REMOVED ? inbox_view_msg_states[slot->state] : "unknown";
    inbox_view_put_cstr(writer, "msg=");
    inbox_view_put_hex(writer, slot->message_id, MAIL_ID_BYTES);
    inbox_view_put_cstr(writer, " | state=");
    inbox_view_put_cstr(writer, state_name);
    inbox_view_put_cstr(writer, " | received=");
    inbox_view_put_i64(writer, slot->received_utc);
    inbox_view_put_cstr(writer, " | closed=");
    if (slot->closed_utc > 0) inbox_view_put_i64(writer, slot->closed_utc);
    else inbox_view_put_cstr(writer, "none");
    inbox_view_put_cstr(writer, " | person=");
    inbox_view_put_u64(writer, slot->person);
    inbox_view_put_cstr(writer, " | window=");
    if (slot->window_closes_utc > 0) inbox_view_put_i64(writer, slot->window_closes_utc);
    else inbox_view_put_cstr(writer, "none");
    inbox_view_put_msg_ref(writer, messages, slot);
}

static void inbox_view_put_reply_head(inbox_view_writer *writer, const mail_reply_slot *slot) {
    const char *state_name = slot->state <= MAIL_REPLY_STATE_WITHDRAWN
                                 ? inbox_view_reply_states[slot->state] : "unknown";
    inbox_view_put_cstr(writer, "reply=");
    inbox_view_put_hex(writer, slot->reply_id, MAIL_ID_BYTES);
    inbox_view_put_cstr(writer, " | state=");
    inbox_view_put_cstr(writer, state_name);
    inbox_view_put_cstr(writer, " | rev=");
    inbox_view_put_u64(writer, slot->revision);
}

static void inbox_view_put_reply_ref(inbox_view_writer *writer, const mail_replies_book *replies,
                                     const mail_reply_slot *slot) {
    uint32_t fate = MAIL_REPLIES_FATE_REMOVED;
    if (slot->swept == 0U) {
        fate = mail_replies_blob_fate(replies, slot->text_hash);
        if (fate > MAIL_REPLIES_FATE_REMOVED) fate = MAIL_REPLIES_FATE_UNKNOWN;
    }
    inbox_view_put_cstr(writer, " | fate=");
    inbox_view_put_cstr(writer, inbox_view_fates[fate]);
    inbox_view_put_cstr(writer, " | blob=");
    if (slot->swept != 0U || fate == MAIL_REPLIES_FATE_REMOVED) {
        inbox_view_put_cstr(writer, "none\n");
        return;
    }
    inbox_view_put_hex(writer, slot->text_hash, MAIL_HASH_BYTES);
    inbox_view_put_cstr(writer, ":");
    inbox_view_put_u64(writer, slot->text_bytes);
    inbox_view_put_cstr(writer, "\n");
}

static void inbox_view_put_reply_row(inbox_view_writer *writer, const mail_replies_book *replies,
                                     const mail_reply_slot *slot) {
    inbox_view_put_reply_head(writer, slot);
    inbox_view_put_cstr(writer, " | author=");
    inbox_view_put_cstr(writer, slot->author_kind == MAIL_AUTHOR_MODEL ? "model" : "person");
    inbox_view_put_cstr(writer, " | disclosure=");
    inbox_view_put_u64(writer, slot->disclosure != 0U ? 1U : 0U);
    inbox_view_put_cstr(writer, " | disclosure_version=");
    inbox_view_put_u64(writer, slot->disclosure_version);
    inbox_view_put_cstr(writer, " | approved_by=");
    inbox_view_put_u64(writer, slot->approved_by);
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) inbox_view_put_cstr(writer, " | action=inbox_reply_resolve");
    else if (slot->state == MAIL_REPLY_STATE_APPROVED) inbox_view_put_cstr(writer, " | status=not supported");
    inbox_view_put_reply_ref(writer, replies, slot);
}

static void inbox_view_put_thread_header(inbox_view_writer *writer, const inbox_view_ctx *ctx,
                                         const uint8_t thread_id[MAIL_ID_BYTES]) {
    const mail_thread_slot *thread = mail_messages_find_thread(ctx->messages, thread_id);
    const mail_reply_thread_slot *reply_thread = mail_replies_find_thread(ctx->replies, thread_id);
    int64_t closes = 0;
    inbox_view_put_cstr(writer, "thread=");
    inbox_view_put_hex(writer, thread_id, MAIL_ID_BYTES);
    inbox_view_put_cstr(writer, " | ch=");
    inbox_view_put_u64(writer, thread != NULL ? thread->channel : 0U);
    inbox_view_put_cstr(writer, " | person_id=");
    inbox_view_put_u64(writer, thread != NULL ? thread->person_id : 0U);
    inbox_view_put_cstr(writer, " | window=");
    if (mail_replies_window_closes_utc(ctx->replies, reply_thread, &closes)) {
        inbox_view_put_i64(writer, closes);
    } else {
        inbox_view_put_cstr(writer, "none");
    }
    inbox_view_put_cstr(writer, "\n");
}

static bool inbox_view_put_msg_checked(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                       const mail_message_slot *slot) {
    inbox_view_writer save = *writer;
    inbox_view_put_msg_row(writer, ctx->messages, slot);
    if (!writer->overflow) return true;
    *writer = save;
    writer->overflow = true;
    return false;
}

static uint32_t inbox_view_append_msgs(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                       uint32_t *out_seen) {
    inbox_view_msg_cursor cursor = {0};
    uint32_t shown = 0;
    for (;;) {
        const mail_message_slot *slot = inbox_view_next_msg(ctx->messages, ctx->answer->thread_id, &cursor);
        if (slot == NULL) break;
        cursor.has_prev = true;
        cursor.received_utc = slot->received_utc;
        memcpy(cursor.message_id, slot->message_id, MAIL_ID_BYTES);
        *out_seen += 1U;
        if (*out_seen <= ctx->answer->offset || writer->overflow) continue;
        if (inbox_view_put_msg_checked(ctx, writer, slot)) shown += 1U;
    }
    return shown;
}

static bool inbox_view_put_reply_checked(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                         const mail_reply_slot *slot) {
    inbox_view_writer save = *writer;
    inbox_view_put_reply_row(writer, ctx->replies, slot);
    if (!writer->overflow) return true;
    *writer = save;
    writer->overflow = true;
    return false;
}

static uint32_t inbox_view_append_replies(const inbox_view_ctx *ctx, inbox_view_writer *writer,
                                          uint32_t *out_seen) {
    inbox_view_reply_cursor cursor = {0};
    uint32_t shown = 0;
    for (;;) {
        const mail_reply_slot *slot = inbox_view_next_reply(ctx->replies, ctx->answer->thread_id, &cursor);
        if (slot == NULL) break;
        cursor.has_prev = true;
        cursor.created_utc = slot->created_utc;
        memcpy(cursor.reply_id, slot->reply_id, MAIL_ID_BYTES);
        *out_seen += 1U;
        if (*out_seen <= ctx->answer->offset || writer->overflow) continue;
        if (inbox_view_put_reply_checked(ctx, writer, slot)) shown += 1U;
    }
    return shown;
}

void inbox_view_render_get(const inbox_view_ctx *ctx) {
    inbox_view_writer writer;
    uint32_t seen = 0;
    uint32_t shown = 0;
    uint16_t rows_u16 = 0;
    inbox_view_writer_init(&writer, ctx->scratch->blob, INBOX_VIEW_BLOB_CAP);
    inbox_view_put_thread_header(&writer, ctx, ctx->answer->thread_id);
    shown += inbox_view_append_msgs(ctx, &writer, &seen);
    shown += inbox_view_append_replies(ctx, &writer, &seen);
    if (writer.overflow || shown > INBOX_VIEW_INLINE_ROWS || writer.used > INBOX_VIEW_INLINE_BYTES) {
        uint32_t remaining = seen > ctx->answer->offset ? seen - ctx->answer->offset : 0U;
        inbox_view_reply_blob(ctx, writer.used, shown, remaining);
        return;
    }
    (void)inbox_view_narrow_u16(shown, &rows_u16);
    inbox_view_reply_buf(ctx, writer.bytes, writer.used, rows_u16);
}
