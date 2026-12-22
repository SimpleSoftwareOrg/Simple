#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static void posting_view_thunk_posting_answered(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    editorial_posting_answered event;
    memcpy(&event, payload, sizeof event);
    posting_view_on_posting_answered(view, head, &event, out);
}

static void posting_view_thunk_io_blob_stored(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    posting_view_on_io_blob_stored(view, head, &event, out);
}

static void posting_view_messages_thunk_summary(void *state, const ev_head *head, const unsigned char *payload) {
    mail_waiting_for_posting event;
    memcpy(&event, payload, sizeof event);
    posting_view_messages_on_summary(state, head, &event);
}

static const ev_emit posting_view_posting_answered_emits[] = {
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = EDITORIAL_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = EDITORIAL_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_handler posting_view_handlers[] = {
    {.kind = EDITORIAL_POSTING_ANSWERED, .least = sizeof(editorial_posting_answered),
     .entry = &editorial_posting_answered_entry, .handle = posting_view_thunk_posting_answered,
     .emits = posting_view_posting_answered_emits,
     .emit_count = sizeof posting_view_posting_answered_emits / sizeof posting_view_posting_answered_emits[0]},
    {.kind = EDITORIAL_IO_BLOB_STORED, .least = sizeof(io_blob_stored),
     .entry = &io_blob_stored_entry, .handle = posting_view_thunk_io_blob_stored},
};

static const ev_fold posting_view_messages_folds[] = {
    {.kind = POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, .least = sizeof(mail_waiting_for_posting),
     .entry = &mail_waiting_for_posting_entry, .fold = posting_view_messages_thunk_summary},
};

static const ev_selector posting_view_selectors[] = {
    {.name = "editorial.posting_view_messages", .offset = 0, .bytes = sizeof(posting_view_state),
     .folds = posting_view_messages_folds,
     .fold_count = sizeof posting_view_messages_folds / sizeof posting_view_messages_folds[0]},
};

static const ev_read posting_view_reads[] = {
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)},
    {.selector = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.week_batch", .bytes = sizeof(week_batch_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.posting_view_messages", .bytes = sizeof(posting_view_state)},
    {.selector = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)},
};

const ev_module posting_view_module = {
    .name = "editorial.posting_view",
    .handlers = posting_view_handlers,
    .handler_count = sizeof posting_view_handlers / sizeof posting_view_handlers[0],
    .reads = posting_view_reads,
    .read_count = sizeof posting_view_reads / sizeof posting_view_reads[0],
    .selectors = posting_view_selectors,
    .selector_count = sizeof posting_view_selectors / sizeof posting_view_selectors[0],
    .state_bytes = sizeof(posting_view_state),
    .scratch_bytes = sizeof(posting_view_scratch),
};

const posts_state *posting_view_read_posts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posts_state));
}

const publications_book *posting_view_read_pubs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(publications_book));
}

const drafting_state *posting_view_read_drafting(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(drafting_state));
}

const posting_alerts_state *posting_view_read_alerts(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(posting_alerts_state));
}

const pub_marks_state *posting_view_read_marks(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(pub_marks_state));
}

const posting_content_state *posting_view_read_content(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(posting_content_state));
}

const rules_state *posting_view_read_rules(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(rules_state));
}

const week_batch_state *posting_view_read_week_batch(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(week_batch_state));
}

const pub_follow_state *posting_view_read_follow(const ev_view *view) {
    return ev_view_state(view, 8, sizeof(pub_follow_state));
}

const posting_view_state *posting_view_read_messages(const ev_view *view) {
    return ev_view_state(view, 9, sizeof(posting_view_state));
}

const posting_setup_state *posting_view_read_owners(const ev_view *view) {
    return ev_view_state(view, 10, sizeof(posting_setup_state));
}

unsigned char *posting_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posting_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool posting_view_emit_io_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
