#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_RULE_SETUP_SRC_WEEK_RULE_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_RULE_SETUP_SRC_WEEK_RULE_SETUP_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/week_rule_setup/week_rule_setup.h"

enum {
    WEEK_RULE_SETUP_ARENA_BYTES = 8192,
    WEEK_RULE_SETUP_TEXT_BYTES = 1024,
    WEEK_RULE_SETUP_SETTING_KIND = 18,
    WEEK_RULE_SETUP_REASON_OK = 0,
    WEEK_RULE_SETUP_REASON_NOT_OWNER = 2,
    WEEK_RULE_SETUP_REASON_BAD_ARGS = 3,
    WEEK_RULE_SETUP_REASON_OUT_OF_RANGE = 5,
    WEEK_RULE_SETUP_REASON_NOT_FOUND = 7,
    WEEK_RULE_SETUP_REASON_DUPLICATE = 8,
    WEEK_RULE_SETUP_REASON_NO_ZONE = 9,
    WEEK_RULE_SETUP_PARSE_OTHER = 0,
    WEEK_RULE_SETUP_PARSE_OK = 1,
    WEEK_RULE_SETUP_PARSE_BAD = 2
};

typedef struct week_rule_setup_scratch {
    _Alignas(16) unsigned char arena[WEEK_RULE_SETUP_ARENA_BYTES];
    char text[WEEK_RULE_SETUP_TEXT_BYTES];
} week_rule_setup_scratch;

typedef struct week_rule_setup_run {
    const call_request *call;
    ev_out *out;
    args_reader *reader;
    args_reader args;
    core_arena_t arena;
    core_buf_t text;
    week_rule_setup_scratch *scratch;
    const posting_setup_state *owners;
    const rules_state *rules;
} week_rule_setup_run;

typedef struct week_rule_setup_spec {
    const char *text;
    uint8_t outcome;
    uint8_t reason;
    uint8_t is_error;
    uint8_t reserved[5];
} week_rule_setup_spec;

typedef struct week_rule_setup_reply_ctx {
    core_str_t text;
} week_rule_setup_reply_ctx;

const posting_setup_state *week_rule_setup_read_owners(const ev_view *view);
const rules_state *week_rule_setup_read_rules(const ev_view *view);
bool week_rule_setup_emit_rule_set(ev_out *out, const editorial_rule_week_batch *event);
bool week_rule_setup_emit_route_story(ev_out *out, const editorial_route_story_set *event);
bool week_rule_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event);
unsigned char *week_rule_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void week_rule_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

#endif
