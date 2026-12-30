#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

static void manual_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event; memcpy(&event, payload, sizeof event); manual_ask_on_call_asked(view, head, &event, out);
}
static void manual_ask_thunk_blob_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_blob_stored event; memcpy(&event, payload, sizeof event); manual_ask_on_blob_stored(view, head, &event, out);
}
static void manual_ask_state_thunk_editor_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_editor_set event; memcpy(&event, payload, sizeof event); manual_ask_state_on_editor_set(state, head, &event);
}
static void manual_ask_state_thunk_approver_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_approver_set event; memcpy(&event, payload, sizeof event); manual_ask_state_on_approver_set(state, head, &event);
}
static void manual_ask_state_thunk_chan_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    manual_ask_state_on_chan_set(state, head, &event, tail);
}
static void manual_ask_state_thunk_chan_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    manual_ask_state_on_chan_desc(state, head, &event, tail);
}
static void manual_ask_state_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_audited event; memcpy(&event, payload, sizeof event); manual_ask_state_on_audited(state, head, &event);
}

static const ev_entry *const manual_ask_slots[] = {
    &editorial_posting_editor_set_entry, &editorial_posting_approver_set_entry,
    &editorial_channel_set_entry, &editorial_channel_desc_entry,
};
static const ev_emit manual_ask_call_emits[] = {
    {.kind = ASSIST_MANUAL_LINK_RECORDED, .most = 1, .entry = &assist_manual_link_recorded_entry},
    {.kind = ASSIST_MANUAL_CLOSED, .most = 1, .entry = &assist_manual_closed_entry},
    {.kind = ASSIST_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = ASSIST_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = ASSIST_MANUAL_AUDITED, .most = 1, .entry = &assist_manual_audited_entry},
    {.kind = ASSIST_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};
static const ev_handler manual_ask_handlers[] = {
    {.kind = ASSIST_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = manual_ask_thunk_call_asked, .emits = manual_ask_call_emits, .emit_count = 6},
    {.kind = ASSIST_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = manual_ask_thunk_blob_stored},
};
static const ev_read manual_ask_reads[] = {
    {.selector = "assist.manual_ask", .bytes = sizeof(manual_ask_state)},
    {.selector = "assist.manual", .bytes = sizeof(manual_state)},
    {.selector = "assist.setup_owners", .bytes = sizeof(desk_setup_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};
static const ev_fold manual_ask_state_folds[] = {
    {.kind = MANUAL_ASK_SLOT_EDITOR, .least = sizeof(editorial_posting_editor_set),
     .entry = &editorial_posting_editor_set_entry, .fold = manual_ask_state_thunk_editor_set},
    {.kind = MANUAL_ASK_SLOT_APPROVER, .least = sizeof(editorial_posting_approver_set),
     .entry = &editorial_posting_approver_set_entry, .fold = manual_ask_state_thunk_approver_set},
    {.kind = MANUAL_ASK_SLOT_CHAN_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = manual_ask_state_thunk_chan_set},
    {.kind = MANUAL_ASK_SLOT_CHAN_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = manual_ask_state_thunk_chan_desc},
    {.kind = ASSIST_MANUAL_AUDITED, .least = sizeof(assist_manual_audited),
     .entry = &assist_manual_audited_entry, .fold = manual_ask_state_thunk_audited},
};
static const ev_selector manual_ask_selectors[] = {
    {.name = "assist.manual_ask", .offset = 0, .bytes = sizeof(manual_ask_state),
     .folds = manual_ask_state_folds, .fold_count = 5},
};
const ev_module manual_ask_module = {
    .name = "assist.manual_ask", .handlers = manual_ask_handlers, .handler_count = 2,
    .reads = manual_ask_reads, .read_count = 4, .selectors = manual_ask_selectors, .selector_count = 1,
    .slots = manual_ask_slots, .slot_count = 4,
    .state_bytes = sizeof(manual_ask_state), .scratch_bytes = sizeof(manual_ask_scratch),
};

const manual_ask_state *manual_ask_read_state(const ev_view *view) { return ev_view_state(view, 0, sizeof(manual_ask_state)); }
const manual_state *manual_ask_read_manual(const ev_view *view) { return ev_view_state(view, 1, sizeof(manual_state)); }
const desk_setup_state *manual_ask_read_owners(const ev_view *view) { enum { row = 2 }; return ev_view_state(view, row, sizeof(desk_setup_state)); }
const posting_content_state *manual_ask_read_content(const ev_view *view) { enum { row = 3 }; return ev_view_state(view, row, sizeof(posting_content_state)); }

unsigned char *manual_ask_emit_link_recorded(ev_out *out, const assist_manual_link_recorded *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_LINK_RECORDED, ASSIST_MANUAL_LINK_RECORDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool manual_ask_emit_closed(ev_out *out, const assist_manual_closed *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *manual_ask_emit_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool manual_ask_emit_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
void manual_ask_emit_audited(ev_out *out, const assist_manual_audited *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_MANUAL_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event); ev_commit(out);
}
unsigned char *manual_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
