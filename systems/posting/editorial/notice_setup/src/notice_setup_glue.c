#include <string.h>

#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

#if defined(enum) || defined(row) || defined(return) || defined(ev_view_state) || defined(view) || defined(sizeof)
#error "a macro changes the read accessors"
#endif

static void notice_setup_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    notice_setup_on_call_asked(view, head, &event, out);
}

static void notice_setup_thunk_switch_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    channels_switch_asked event;
    memcpy(&event, payload, sizeof event);
    notice_setup_on_switch_asked(view, head, &event, out);
}

static const ev_emit notice_setup_call_asked_emits[] = {
    {.kind = EDITORIAL_NOTICES_SET, .most = 2, .entry = &editorial_notices_set_entry},
    {.kind = EDITORIAL_SETUP_AUDITED, .most = 1, .entry = &editorial_setup_audited_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit notice_setup_switch_asked_emits[] = {
    {.kind = EDITORIAL_SWITCH_AGREED, .most = 1, .entry = &editorial_switch_agreed_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler notice_setup_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = notice_setup_thunk_call_asked, .emits = notice_setup_call_asked_emits,
     .emit_count = sizeof notice_setup_call_asked_emits / sizeof notice_setup_call_asked_emits[0]},
    {.kind = CHANNELS_SWITCH_ASKED, .least = sizeof(channels_switch_asked), .entry = &channels_switch_asked_entry,
     .handle = notice_setup_thunk_switch_asked, .emits = notice_setup_switch_asked_emits,
     .emit_count = sizeof notice_setup_switch_asked_emits / sizeof notice_setup_switch_asked_emits[0]},
};

static const ev_read notice_setup_reads[] = {
    {.selector = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.posting_access", .bytes = sizeof(posting_ask_access)},
    {.selector = "editorial.notices", .bytes = sizeof(notices_state)},
    {.selector = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)},
};

const ev_module notice_setup_module = {
    .name = "editorial.notice_setup",
    .handlers = notice_setup_handlers,
    .handler_count = sizeof notice_setup_handlers / sizeof notice_setup_handlers[0],
    .reads = notice_setup_reads,
    .read_count = sizeof notice_setup_reads / sizeof notice_setup_reads[0],
    .scratch_bytes = sizeof(notice_setup_scratch),
};

const posting_alerts_state *notice_setup_read_alerts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_alerts_state));
}

const posting_content_state *notice_setup_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

const posts_state *notice_setup_read_posts(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(posts_state));
}

const publications_book *notice_setup_read_pubs(const ev_view *view) {
    enum { row = 3 };
    return ev_view_state(view, row, sizeof(publications_book));
}

const drafting_state *notice_setup_read_drafting(const ev_view *view) {
    enum { row = 4 };
    return ev_view_state(view, row, sizeof(drafting_state));
}

const rules_state *notice_setup_read_rules(const ev_view *view) {
    enum { row = 5 };
    return ev_view_state(view, row, sizeof(rules_state));
}

const posting_ask_access *notice_setup_read_access(const ev_view *view) {
    enum { row = 6 };
    return ev_view_state(view, row, sizeof(posting_ask_access));
}

const notices_state *notice_setup_read_notices(const ev_view *view) {
    enum { row = 7 };
    return ev_view_state(view, row, sizeof(notices_state));
}

const posting_setup_state *notice_setup_read_owners(const ev_view *view) {
    enum { row = 8 };
    return ev_view_state(view, row, sizeof(posting_setup_state));
}

bool notice_setup_emit_notices_set(ev_out *out, const editorial_notices_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_NOTICES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void notice_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void notice_setup_emit_switch_agreed(ev_out *out, const editorial_switch_agreed *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SWITCH_AGREED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *notice_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const pub_follow_state *notice_setup_read_follow(const ev_view *view) {
    enum { row = 9 };
    return ev_view_state(view, row, sizeof(pub_follow_state));
}

const pub_marks_state *notice_setup_read_marks(const ev_view *view) {
    enum { row = 10 };
    return ev_view_state(view, row, sizeof(pub_marks_state));
}
