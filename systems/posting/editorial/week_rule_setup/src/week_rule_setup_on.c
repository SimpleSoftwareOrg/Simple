#include <string.h>

#include "systems/posting/editorial/week_rule_setup/src/week_rule_setup_internal.h"
#include "lib/view/rows/rows.h"

static const char *const RULE_NAMES[2] = {"kind", "channel"};
static const char *const STORY_KEYS[4] = {"kind", "route_id", "channel", "story"};
static const char *const ADD_NAME = "week_batch_add";
static const char *const REMOVE_NAME = "week_batch_remove";
static const char *const STORY_NAME = "route_story";

static uint8_t week_rule_setup_channel_byte(uint64_t raw) {
    uint8_t narrowed = 0u;
    memcpy(&narrowed, &raw, sizeof narrowed);
    return narrowed;
}

static void week_rule_setup_fill_reply(rows *builder, const void *subject) {
    const week_rule_setup_reply_ctx *context = subject;
    rows_begin(builder, 0u);
    rows_text(builder, 0u, context->text);
}

static void week_rule_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    week_rule_setup_reply_ctx context = {.text = text};
    rows_reply reply = {.fill = week_rule_setup_fill_reply, .subject = &context, .is_error = is_error};
    call_reply fixed;
    uint32_t tail_bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail;
    if (out == NULL || tail_bytes > CALL_REPLY_MAX) {
        return;
    }
    tail = week_rule_setup_emit_call_reply(out, &fixed, tail_bytes);
    if (tail == NULL) {
        return;
    }
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(out);
}

static void week_rule_setup_emit_audit(const week_rule_setup_run *run, uint8_t outcome, uint8_t reason) {
    editorial_setup_audited audit;
    memset(&audit, 0, sizeof audit);
    audit.call_conn = run->call->ticket.conn;
    audit.person = run->call->ticket.person;
    audit.action = run->call->ticket.tool;
    audit.caller = run->call->ticket.caller;
    audit.setting_kind = WEEK_RULE_SETUP_SETTING_KIND;
    audit.outcome = outcome;
    audit.reason = reason;
    (void)week_rule_setup_emit_setup_audited(run->out, &audit);
}

static void week_rule_setup_finish(const week_rule_setup_run *run, const week_rule_setup_spec *spec) {
    week_rule_setup_emit_audit(run, spec->outcome, spec->reason);
    week_rule_setup_send_reply(run->out, run->call->ticket.conn, core_str_from_cstr(spec->text), spec->is_error);
}

static void week_rule_setup_refuse(const week_rule_setup_run *run, uint8_t outcome, uint8_t reason, const char *text) {
    week_rule_setup_spec spec = {.text = text, .outcome = outcome, .reason = reason, .is_error = 1u};
    week_rule_setup_finish(run, &spec);
}

static bool week_rule_setup_open_reader(week_rule_setup_run *run, const ev_view *view) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) {
        return false;
    }
    core_arena_init(&run->arena, run->scratch->arena, sizeof run->scratch->arena);
    core_buf_init(&run->text, run->scratch->text, sizeof run->scratch->text - 1u);
    return args_open(run->reader, &run->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &run->text);
}

static bool week_rule_setup_kind_ours(const core_str_t *kind) {
    return core_str_eq(*kind, core_str_from_cstr(ADD_NAME)) ||
           core_str_eq(*kind, core_str_from_cstr(REMOVE_NAME)) ||
           core_str_eq(*kind, core_str_from_cstr(STORY_NAME));
}

static uint8_t week_rule_setup_parse_kind(const week_rule_setup_run *run, core_str_t *out_kind) {
    args_field kind_field = {"kind", "Refused: rule kind is required.\n",
                             "Refused: rule kind must be a closed enum string.\n",
                             "Refused: rule kind must be a closed enum string.\n", 0, 0};
    if (args_string(run->reader, &kind_field, out_kind) != ARGS_GIVEN || !week_rule_setup_kind_ours(out_kind)) {
        return WEEK_RULE_SETUP_PARSE_OTHER;
    }
    return WEEK_RULE_SETUP_PARSE_OK;
}

static uint8_t week_rule_setup_parse(const week_rule_setup_run *run, core_str_t kind, uint8_t *out_channel,
                                     uint8_t *out_enabled) {
    args_keys keys = {.names = RULE_NAMES, .count = 2u};
    args_field channel_field = {"channel", "Refused: channel is required (1..16).\n",
                                "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1,
                                EDITORIAL_CHANNELS_MAX};
    uint64_t raw_channel = 0u;
    if (!args_known(run->reader, &keys) || args_u64(run->reader, &channel_field, &raw_channel) != ARGS_GIVEN ||
        args_failing(run->reader)) {
        return WEEK_RULE_SETUP_PARSE_BAD;
    }
    if (raw_channel < 1u || raw_channel > EDITORIAL_CHANNELS_MAX) {
        return WEEK_RULE_SETUP_PARSE_BAD;
    }
    *out_channel = week_rule_setup_channel_byte(raw_channel);
    *out_enabled = core_str_eq(kind, core_str_from_cstr(ADD_NAME)) ? 1u : 0u;
    return WEEK_RULE_SETUP_PARSE_OK;
}

static bool week_rule_setup_emit_rule(ev_out *out, uint8_t channel, uint8_t enabled) {
    editorial_rule_week_batch event;
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.enabled = enabled;
    return week_rule_setup_emit_rule_set(out, &event);
}

static bool week_rule_setup_add_ok(const week_rule_setup_run *run, uint8_t channel, uint8_t enabled) {
    if (enabled == 1u && rules_week_batch_enabled(run->rules, channel)) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_REFUSED, WEEK_RULE_SETUP_REASON_DUPLICATE,
                               "Refused: week batch rule is already on.\n");
        return false;
    }
    if (enabled == 0u && !rules_week_batch_enabled(run->rules, channel)) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_NOT_FOUND, WEEK_RULE_SETUP_REASON_NOT_FOUND,
                               "Not found: week batch rule is not set.\n");
        return false;
    }
    if (enabled == 1u && (run->rules->zone_set != 1u || !rules_zone_valid(&run->rules->zone))) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_REFUSED, WEEK_RULE_SETUP_REASON_NO_ZONE,
                               "Refused: set timezone rule before enabling week batch.\n");
        return false;
    }
    return true;
}

static bool week_rule_setup_check_state(const week_rule_setup_run *run, uint8_t channel, uint8_t enabled) {
    week_rule_setup_spec spec = {.text = "Updated week batch rule.\n", .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED};
    if (!week_rule_setup_add_ok(run, channel, enabled)) {
        return false;
    }
    if (!week_rule_setup_emit_rule(run->out, channel, enabled)) {
        return false;
    }
    week_rule_setup_finish(run, &spec);
    return true;
}


static bool week_rule_setup_story_valid(const editorial_route_story_set *item) {
    if (item->route_id > EDITORIAL_ROUTES_MAX) return false;
    if (item->channel < 1u || item->channel > EDITORIAL_CHANNELS_MAX) return false;
    return item->story <= 1u;
}

static bool week_rule_setup_parse_story(const week_rule_setup_run *run, editorial_route_story_set *item) {
    args_keys keys = {.names = STORY_KEYS, .count = 4u};
    args_field route_field = {"route_id", "Refused: route_id is required (0..64).\n", "Refused: route_id must be 0..64.\n",
                              "Refused: route_id must be 0..64.\n", 0, EDITORIAL_ROUTES_MAX};
    args_field channel_field = {"channel", "Refused: channel is required (1..16).\n", "Refused: channel must be 1..16.\n",
                                "Refused: channel must be 1..16.\n", 1, EDITORIAL_CHANNELS_MAX};
    args_field story_field = {"story", "Refused: story boolean is required.\n", "Refused: story must be true or false.\n",
                              "Refused: story must be true or false.\n", 0, 0};
    uint64_t raw_route = 0u, raw_channel = 0u; bool story = false;
    (void)args_known(run->reader, &keys);
    if (args_u64(run->reader, &route_field, &raw_route) != ARGS_GIVEN ||
        args_u64(run->reader, &channel_field, &raw_channel) != ARGS_GIVEN ||
        args_bool(run->reader, &story_field, &story) != ARGS_GIVEN || args_failing(run->reader)) return false;
    item->route_id = week_rule_setup_channel_byte(raw_route); item->channel = week_rule_setup_channel_byte(raw_channel); item->story = story ? 1u : 0u;
    return week_rule_setup_story_valid(item) && raw_route <= EDITORIAL_ROUTES_MAX;
}

static void week_rule_setup_apply_story(week_rule_setup_run *run) {
    editorial_route_story_set item;
    week_rule_setup_spec spec = {.text = "Updated route story setting.\n", .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED};
    memset(&item, 0, sizeof item);
    if (!week_rule_setup_parse_story(run, &item)) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_INVALID, WEEK_RULE_SETUP_REASON_OUT_OF_RANGE,
                               "Refused: route_story needs route_id 0..64, channel 1..16 and story boolean.\n");
        return;
    }
    if (!week_rule_setup_emit_route_story(run->out, &item)) return;
    week_rule_setup_finish(run, &spec);
}

static bool week_rule_setup_own_address(const ev_view *view, const call_request *event) {
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    uint32_t system = event->address.system;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) {
        return false;
    }
    return event->address.slot == expected_slot;
}

static bool week_rule_setup_ticket_ok(const call_request *event) {
    if (event->ticket.tool != POSTING_SETUP_TOOL_RULE || event->ticket.reserved != 0u) {
        return false;
    }
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) {
        return false;
    }
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool week_rule_setup_load(week_rule_setup_run *run, const ev_view *view) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(run->out, &room);
    run->owners = week_rule_setup_read_owners(view);
    run->rules = week_rule_setup_read_rules(view);
    run->reader = &run->args;
    if (run->scratch == NULL || room < sizeof *run->scratch || run->owners == NULL || run->rules == NULL) {
        return false;
    }
    return week_rule_setup_open_reader(run, view);
}

static void week_rule_setup_apply(week_rule_setup_run *run, core_str_t kind) {
    uint8_t channel = 0u;
    uint8_t enabled = 0u;
    if (core_str_eq(kind, core_str_from_cstr(STORY_NAME))) {
        week_rule_setup_apply_story(run);
        return;
    }
    if (week_rule_setup_parse(run, kind, &channel, &enabled) != WEEK_RULE_SETUP_PARSE_OK) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_INVALID, WEEK_RULE_SETUP_REASON_OUT_OF_RANGE,
                               "Refused: week_batch_add or week_batch_remove needs channel 1..16.\n");
        return;
    }
    (void)week_rule_setup_check_state(run, channel, enabled);
}

static void week_rule_setup_dispatch(week_rule_setup_run *run) {
    core_str_t kind = {0};
    if (week_rule_setup_parse_kind(run, &kind) != WEEK_RULE_SETUP_PARSE_OK) {
        return;
    }
    if (!posting_setup_is_owner(run->owners, &run->call->ticket)) {
        week_rule_setup_refuse(run, EDITORIAL_SETUP_OUTCOME_REFUSED, WEEK_RULE_SETUP_REASON_NOT_OWNER,
                               "Refused: only an active owner may use posting setup actions.\n");
        return;
    }
    week_rule_setup_apply(run, kind);
}

void week_rule_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    week_rule_setup_run run;
    (void)head;
    if (view == NULL || event == NULL || out == NULL || !week_rule_setup_ticket_ok(event) ||
        !week_rule_setup_own_address(view, event)) {
        return;
    }
    memset(&run, 0, sizeof run);
    run.call = event;
    run.out = out;
    if (!week_rule_setup_load(&run, view)) {
        return;
    }
    week_rule_setup_dispatch(&run);
}
