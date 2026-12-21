#include <string.h>

#include "systems/posting/editorial/week_rule_setup/src/week_rule_setup_internal.h"

static void week_rule_setup_thunk_call_asked(const ev_view *view, const ev_head *head,
                                             const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    week_rule_setup_on_call_asked(view, head, &event, out);
}

static const ev_emit week_rule_setup_shared_emits[] = {
    {.kind = EDITORIAL_RULE_WEEK_BATCH_SET, .most = 1, .entry = &editorial_rule_week_batch_set_entry},
    {.kind = EDITORIAL_ROUTE_STORY_SET, .most = 1, .entry = &editorial_route_story_set_entry},
    {.kind = EDITORIAL_SETUP_AUDITED, .most = 1, .entry = &editorial_setup_audited_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler week_rule_setup_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = week_rule_setup_thunk_call_asked, .emits = week_rule_setup_shared_emits,
     .emit_count = sizeof week_rule_setup_shared_emits / sizeof week_rule_setup_shared_emits[0]},
};

static const ev_read week_rule_setup_reads[] = {
    {.selector = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
};

const ev_module week_rule_setup_module = {
    .name = "editorial.week_rule_setup",
    .handlers = week_rule_setup_handlers,
    .handler_count = sizeof week_rule_setup_handlers / sizeof week_rule_setup_handlers[0],
    .reads = week_rule_setup_reads,
    .read_count = sizeof week_rule_setup_reads / sizeof week_rule_setup_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(week_rule_setup_scratch),
};

const posting_setup_state *week_rule_setup_read_owners(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_setup_state));
}

const rules_state *week_rule_setup_read_rules(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(rules_state));
}

bool week_rule_setup_emit_rule_set(ev_out *out, const editorial_rule_week_batch *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_WEEK_BATCH_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool week_rule_setup_emit_route_story(ev_out *out, const editorial_route_story_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_ROUTE_STORY_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool week_rule_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *week_rule_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
