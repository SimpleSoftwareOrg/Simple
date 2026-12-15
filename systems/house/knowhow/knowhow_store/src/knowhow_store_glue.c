#include "systems/house/knowhow/knowhow_store/src/knowhow_store_glue.h"

#include <stddef.h>
#include <string.h>

static void knowhow_store_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    knowhow_store_on_started(view, head, &event, out);
}

static void knowhow_store_thunk_io_blob_stored(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    knowhow_store_on_io_blob_stored(view, head, &event, out);
}

static void knowhow_store_texts_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_article_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    knowhow_store_texts_on_article_set(state, head, &event, tail);
}

static void knowhow_store_texts_thunk_body_stored(void *state, const ev_head *head, const unsigned char *payload) {
    knowhow_body_stored event;
    memcpy(&event, payload, sizeof event);
    knowhow_store_texts_on_body_stored(state, head, &event);
}

static const ev_emit knowhow_store_started_emits[] = {
    {.kind = KNOWHOW_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = KNOWHOW_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_emit knowhow_store_io_blob_stored_emits[] = {
    {.kind = KNOWHOW_BODY_STORED, .most = 1, .entry = &knowhow_body_stored_entry},
    {.kind = KNOWHOW_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = KNOWHOW_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_handler knowhow_store_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = knowhow_store_thunk_started,
     .emits = knowhow_store_started_emits,
     .emit_count = sizeof knowhow_store_started_emits / sizeof knowhow_store_started_emits[0]},
    {.kind = KNOWHOW_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = knowhow_store_thunk_io_blob_stored, .emits = knowhow_store_io_blob_stored_emits,
     .emit_count = sizeof knowhow_store_io_blob_stored_emits / sizeof knowhow_store_io_blob_stored_emits[0]},
};

static const ev_fold knowhow_store_texts_folds[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .least = sizeof(knowhow_article_set), .entry = &knowhow_article_set_entry,
     .fold = knowhow_store_texts_thunk_article_set},
    {.kind = KNOWHOW_BODY_STORED, .least = sizeof(knowhow_body_stored), .entry = &knowhow_body_stored_entry,
     .fold = knowhow_store_texts_thunk_body_stored},
};

static const ev_selector knowhow_store_selectors[] = {
    {.name = "knowhow.unstored", .offset = offsetof(knowhow_store_state, texts), .bytes = sizeof(knowhow_store_texts),
     .folds = knowhow_store_texts_folds, .fold_count = sizeof knowhow_store_texts_folds / sizeof knowhow_store_texts_folds[0]},
};

static const ev_read knowhow_store_reads[] = {
    {.selector = "knowhow.book", .bytes = sizeof(knowhow_book)},
    {.selector = "knowhow.text", .bytes = sizeof(knowhow_text)},
    {.selector = "knowhow.unstored", .bytes = sizeof(knowhow_store_texts)},
};

const ev_module knowhow_store_module = {
    .name = "knowhow.store",
    .handlers = knowhow_store_handlers,
    .handler_count = sizeof knowhow_store_handlers / sizeof knowhow_store_handlers[0],
    .reads = knowhow_store_reads,
    .read_count = sizeof knowhow_store_reads / sizeof knowhow_store_reads[0],
    .selectors = knowhow_store_selectors,
    .selector_count = sizeof knowhow_store_selectors / sizeof knowhow_store_selectors[0],
    .state_bytes = sizeof(knowhow_store_state),
};

unsigned char *knowhow_store_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool knowhow_store_emit_io_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_store_emit_body_stored(ev_out *out, const knowhow_body_stored *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_BODY_STORED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

const knowhow_book *knowhow_store_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(knowhow_book));
}

const knowhow_text *knowhow_store_read_text(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(knowhow_text));
}

const knowhow_store_texts *knowhow_store_read_texts(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(knowhow_store_texts));
}
