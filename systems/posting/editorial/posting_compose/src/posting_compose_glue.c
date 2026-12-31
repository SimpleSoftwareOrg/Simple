#include <string.h>

#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"

static void posting_compose_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    posting_compose_on_call_asked(view, head, &event, out);
}

static const ev_emit posting_compose_call_asked_emits[] = {
    {.kind = EDITORIAL_POST_IMAGES_SET, .most = 1, .entry = &editorial_post_images_set_entry},
    {.kind = EDITORIAL_POST_NAMES_SET, .most = 1, .entry = &editorial_post_names_set_entry},
    {.kind = EDITORIAL_DRAFT_WANTED, .most = 1, .entry = &editorial_draft_wanted_entry},
    {.kind = EDITORIAL_POSTING_AUDITED, .most = 1, .entry = &editorial_posting_audited_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler posting_compose_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = posting_compose_thunk_call_asked, .emits = posting_compose_call_asked_emits,
     .emit_count = sizeof posting_compose_call_asked_emits / sizeof posting_compose_call_asked_emits[0]},
};

static const ev_read posting_compose_reads[] = {
    {.selector = "editorial.posting_access", .bytes = sizeof(posting_ask_access)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)},
};

const ev_module posting_compose_module = {
    .name = "editorial.posting_compose",
    .handlers = posting_compose_handlers,
    .handler_count = sizeof posting_compose_handlers / sizeof posting_compose_handlers[0],
    .reads = posting_compose_reads,
    .read_count = sizeof posting_compose_reads / sizeof posting_compose_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(posting_compose_scratch),
};

const posting_ask_access *posting_compose_read_access(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_ask_access));
}

const posts_state *posting_compose_read_posts(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posts_state));
}

const posting_alerts_state *posting_compose_read_alerts(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(posting_alerts_state));
}

const rules_state *posting_compose_read_rules(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(rules_state));
}

const posting_content_state *posting_compose_read_content(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(posting_content_state));
}

const publications_book *posting_compose_read_publications(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(publications_book));
}

unsigned char *posting_compose_emit_images(ev_out *out, const editorial_post_images_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_IMAGES_SET, EDITORIAL_POST_IMAGES_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posting_compose_emit_draft_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_DRAFT_WANTED, EDITORIAL_DRAFT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const drafting_state *posting_compose_read_drafting(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(drafting_state));
}

const pub_follow_state *posting_compose_read_follow(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(pub_follow_state));
}

const pub_marks_state *posting_compose_read_marks(const ev_view *view) {
    enum { row = 8 }; return ev_view_state(view, row, sizeof(pub_marks_state));
}

bool posting_compose_emit_names(ev_out *out, const editorial_post_names_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_NAMES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void posting_compose_emit_audited(ev_out *out, const editorial_posting_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *posting_compose_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
