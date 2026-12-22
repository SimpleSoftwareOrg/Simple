#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_SRC_POSTING_COMPOSE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_SRC_POSTING_COMPOSE_INTERNAL_H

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
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_COMPOSE_ARENA_BYTES = 98304,
    POSTING_COMPOSE_WORDS_BYTES = 256,
    POSTING_COMPOSE_HEX_BYTES = 32
};

typedef struct posting_compose_scratch {
    _Alignas(16) unsigned char arena[POSTING_COMPOSE_ARENA_BYTES];
    char words[POSTING_COMPOSE_WORDS_BYTES];
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_draft_wanted wanted;
    editorial_rejected rejected;
    rules_text_answer text_answer;
    posting_content_channel channel;
} posting_compose_scratch;

typedef struct posting_compose_run {
    const call_request *call;
    ev_out *out;
    posting_compose_scratch *scratch;
    const posting_ask_access *access;
    const posts_state *posts;
    const rules_state *rules;
    const posting_content_state *content;
} posting_compose_run;

typedef struct posting_compose_input {
    core_str_t key;
    core_str_t text;
    int64_t start_utc;
    uint8_t channel;
    uint8_t brand;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t reserved[4];
} posting_compose_input;

typedef struct posting_compose_answer {
    core_str_t words;
    const uint8_t *post_id;
    uint64_t units;
    uint64_t limit;
    uint8_t audit_outcome;
    uint8_t reason;
    uint8_t reserved[6];
} posting_compose_answer;

const posting_ask_access *posting_compose_read_access(const ev_view *view);
const posts_state *posting_compose_read_posts(const ev_view *view);
const rules_state *posting_compose_read_rules(const ev_view *view);
const posting_content_state *posting_compose_read_content(const ev_view *view);
unsigned char *posting_compose_emit_draft_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
bool posting_compose_emit_audited(ev_out *out, const editorial_posting_audited *event);
unsigned char *posting_compose_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

bool posting_compose_parse(const posting_compose_run *run, core_str_t tail, posting_compose_input *input);
void posting_compose_answer_call(const posting_compose_run *run, const posting_compose_answer *answer);
void posting_compose_refuse(const posting_compose_run *run, uint8_t audit_outcome, uint8_t reason, const char *words);
void posting_compose_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

#endif
