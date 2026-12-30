#include <string.h>

#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"

static void form_setup_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    form_setup_on_call_asked(view, head, &event, out);
}

static const ev_emit form_setup_call_asked_emits[] = {
    {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .most = 1, .entry = &editorial_rule_week_batch_set_entry},
    {.kind = EDITORIAL_ROUTE_STORY_SET, .most = 1, .entry = &editorial_route_story_set_entry},
    {.kind = EDITORIAL_ROUTE_FORM_SET, .most = 1, .entry = &editorial_route_form_set_entry},
    {.kind = EDITORIAL_IMAGE_FORM_SET, .most = 1, .entry = &editorial_image_form_set_entry},
    {.kind = EDITORIAL_CHANNEL_ACCOUNT, .most = 1, .entry = &editorial_channel_account_entry},
    {.kind = EDITORIAL_SETUP_AUDITED, .most = 1, .entry = &editorial_setup_audited_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler form_setup_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = form_setup_thunk_call_asked, .emits = form_setup_call_asked_emits,
     .emit_count = sizeof form_setup_call_asked_emits / sizeof form_setup_call_asked_emits[0]},
};

static const ev_read form_setup_reads[] = {
    {.selector = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
};

const ev_module form_setup_module = {
    .name = "editorial.form_setup",
    .handlers = form_setup_handlers,
    .handler_count = sizeof form_setup_handlers / sizeof form_setup_handlers[0],
    .reads = form_setup_reads,
    .read_count = sizeof form_setup_reads / sizeof form_setup_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(form_setup_scratch),
};

const posting_setup_state *form_setup_read_owners(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_setup_state));
}

const posting_content_state *form_setup_read_content(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_content_state));
}

const drafting_state *form_setup_read_drafting(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(drafting_state));
}

const rules_state *form_setup_read_rules(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(rules_state));
}

bool form_setup_emit_rule_set(ev_out *out, const editorial_rule_week_batch *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_WEEK_BATCH_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool form_setup_emit_route_story(ev_out *out, const editorial_route_story_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_ROUTE_STORY_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool form_setup_emit_route(ev_out *out, const editorial_route_form_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_ROUTE_FORM_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool form_setup_emit_account(ev_out *out, const editorial_channel_account *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CHANNEL_ACCOUNT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *form_setup_emit_image(ev_out *out, const editorial_image_form_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IMAGE_FORM_SET, EDITORIAL_IMAGE_FORM_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

void form_setup_emit_audited(ev_out *out, const editorial_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *form_setup_emit_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
