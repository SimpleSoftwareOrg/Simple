#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

static void emit_malformed(const sources_hook_received *event, ev_out *out) {
    sources_hook_ended ended;
    memset(&ended, 0, sizeof ended);
    memcpy(ended.blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
    ended.malformed = 1;
    ended.product = event->product;
    (void)hooks_in_emit_ended(out, &ended);
}

static void init_parse_work(const hooks_in_book *book, const sources_hook_received *event,
                            hooks_in_parse_work *work) {
    memset(work, 0, sizeof *work);
    memcpy(work->blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
    work->arrived_utc = event->arrived_utc;
    work->dm_window_s = hooks_in_dm_window_s(book);
    work->comment_window_s = hooks_in_comment_window_s(book);
    work->product = event->product;
    memcpy(work->ended.blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
    work->ended.product = event->product;
}

static bool emit_item_window(const hooks_in_parse_work *work, uint16_t index, ev_out *out) {
    sources_message_window window;
    if (work->seen[index].window_closes_utc <= 0) return true;
    memset(&window, 0, sizeof window);
    memcpy(window.ext_id_hash, work->ready[index].ext_id_hash, SOURCES_HASH_BYTES);
    window.window_closes_utc = work->seen[index].window_closes_utc;
    window.channel = work->ready[index].channel;
    return hooks_in_emit_message_window(out, &window);
}

static void emit_accepted_items(const hooks_in_parse_work *work, ev_out *out) {
    for (uint16_t index = 0; index < work->ended.accepted; index++) {
        if (!hooks_in_emit_message_ready(out, &work->ready[index])) return;
        if (!emit_item_window(work, index, out)) return;
        if (!hooks_in_emit_text_span(out, &work->span[index])) return;
        if (!hooks_in_emit_seen(out, &work->seen[index])) return;
        if (work->has_recipient[index] != 0U &&
            !hooks_in_emit_recipient_blob_long(out, &work->recipient[index])) return;
    }
}

static bool fetch_valid_blob(const ev_view *view, const sources_hook_received *event, core_str_t *out_body) {
    uint32_t blob_bytes = 0;
    const unsigned char *raw = ev_view_blob(view, event->blob_hash, &blob_bytes);
    if (raw == NULL || blob_bytes == 0 || blob_bytes != event->byte_count) return false;
    if (blob_bytes > SOURCES_TEXT_BYTES_MAX) return false;
    *out_body = (core_str_t){(const char *)raw, blob_bytes};
    return true;
}

static void fail_after_parse(hooks_in_parse_work *work, const sources_hook_received *event, ev_out *out) {
    memset(work->reader.text, 0, sizeof work->reader.text);
    emit_malformed(event, out);
}

void hooks_in_on_received(const ev_view *view, const ev_head *head,
                          const sources_hook_received *event, ev_out *out) {
    const hooks_in_book *book = hooks_in_read_book(view);
    uint32_t room_bytes = 0;
    core_str_t body;
    hooks_in_parse_work *work = ev_scratch(out, &room_bytes);
    (void)head;
    if (book == NULL || book->disabled != 0 || event == NULL || !hooks_in_valid_product(event->product)) return;
    if (!fetch_valid_blob(view, event, &body) || work == NULL || room_bytes < sizeof *work) {
        emit_malformed(event, out);
        return;
    }
    init_parse_work(book, event, work);
    if (!hooks_in_parse_body(book, work, body)) {
        fail_after_parse(work, event, out);
        return;
    }
    memset(work->reader.text, 0, sizeof work->reader.text);
    emit_accepted_items(work, out);
    (void)hooks_in_emit_ended(out, &work->ended);
}
