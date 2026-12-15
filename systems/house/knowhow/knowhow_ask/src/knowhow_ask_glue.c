#include <stddef.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static void knowhow_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    knowhow_ask_on_call_asked(view, head, &event, out);
}

static void knowhow_ask_thunk_io_blob_stored(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    knowhow_ask_on_io_blob_stored(view, head, &event, out);
}

static void knowhow_ask_thunk_version_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    knowhow_version_wanted event;
    memcpy(&event, payload, sizeof event);
    knowhow_ask_on_version_wanted(view, head, &event, out);
}

static const ev_emit knowhow_ask_call_asked_emits[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .most = 1, .entry = &knowhow_article_set_entry},
    {.kind = KNOWHOW_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = KNOWHOW_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = KNOWHOW_VERSION_WANTED, .most = 1, .entry = &knowhow_version_wanted_entry},
    {.kind = KNOWHOW_LINKED, .most = 1, .entry = &knowhow_linked_entry},
    {.kind = KNOWHOW_CHECKED, .most = 1, .entry = &knowhow_checked_entry},
    {.kind = KNOWHOW_ARCHIVED, .most = 1, .entry = &knowhow_archived_entry},
    {.kind = KNOWHOW_REQUIRED_SET, .most = 1, .entry = &knowhow_required_set_entry},
    {.kind = KNOWHOW_READ, .most = 1, .entry = &knowhow_read_entry},
    {.kind = KNOWHOW_READERS_SET, .most = 1, .entry = &knowhow_readers_set_entry},
    {.kind = KNOWHOW_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit knowhow_ask_io_blob_stored_emits[] = {
    {.kind = KNOWHOW_BODY_STORED, .most = 1, .entry = &knowhow_body_stored_entry},
};

static const ev_emit knowhow_ask_version_wanted_emits[] = {
    {.kind = KNOWHOW_ARTICLE_SET, .most = 1, .entry = &knowhow_article_set_entry},
    {.kind = KNOWHOW_BODY_STORED, .most = 1, .entry = &knowhow_body_stored_entry},
    {.kind = KNOWHOW_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler knowhow_ask_handlers[] = {
    {.kind = KNOWHOW_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = knowhow_ask_thunk_call_asked,
     .emits = knowhow_ask_call_asked_emits,
     .emit_count = sizeof knowhow_ask_call_asked_emits / sizeof knowhow_ask_call_asked_emits[0]},
    {.kind = KNOWHOW_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = knowhow_ask_thunk_io_blob_stored, .emits = knowhow_ask_io_blob_stored_emits,
     .emit_count = sizeof knowhow_ask_io_blob_stored_emits / sizeof knowhow_ask_io_blob_stored_emits[0]},
    {.kind = KNOWHOW_VERSION_WANTED, .least = sizeof(knowhow_version_wanted), .entry = &knowhow_version_wanted_entry,
     .handle = knowhow_ask_thunk_version_wanted, .emits = knowhow_ask_version_wanted_emits,
     .emit_count = sizeof knowhow_ask_version_wanted_emits / sizeof knowhow_ask_version_wanted_emits[0]},
};

static const ev_read knowhow_ask_reads[] = {
    {.selector = "house.roles", .bytes = sizeof(house_roles_book)},
    {.selector = "knowhow.book", .bytes = sizeof(knowhow_book)},
    {.selector = "knowhow.text", .bytes = sizeof(knowhow_text)},
    {.selector = "knowhow.receipts", .bytes = sizeof(knowhow_receipts)},
};

const ev_module knowhow_ask_module = {
    .name = "knowhow.ask",
    .handlers = knowhow_ask_handlers,
    .handler_count = sizeof knowhow_ask_handlers / sizeof knowhow_ask_handlers[0],
    .reads = knowhow_ask_reads,
    .read_count = sizeof knowhow_ask_reads / sizeof knowhow_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(knowhow_ask_scratch),
};

unsigned char *knowhow_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *knowhow_ask_emit_article_set(ev_out *out, const knowhow_article_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_ARTICLE_SET, KNOWHOW_ASK_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *knowhow_ask_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool knowhow_ask_emit_io_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_body_stored(ev_out *out, const knowhow_body_stored *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_BODY_STORED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_version_wanted(ev_out *out, const knowhow_version_wanted *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_VERSION_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_linked(ev_out *out, const knowhow_linked *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_LINKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_checked(ev_out *out, const knowhow_checked *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_CHECKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_archived(ev_out *out, const knowhow_archived *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_ARCHIVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_required_set(ev_out *out, const knowhow_required_set *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_REQUIRED_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_readers_set(ev_out *out, const knowhow_readers_set *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_READERS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool knowhow_ask_emit_read(ev_out *out, const knowhow_read *event) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}


const house_roles_book *knowhow_ask_read_roles(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(house_roles_book));
}

const knowhow_book *knowhow_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(knowhow_book));
}

const knowhow_text *knowhow_ask_read_text(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(knowhow_text));
}

const knowhow_receipts *knowhow_ask_read_receipts(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(knowhow_receipts));
}
