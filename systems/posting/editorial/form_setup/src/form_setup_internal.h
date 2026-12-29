#ifndef SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_SRC_FORM_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_SRC_FORM_SETUP_INTERNAL_H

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
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/form_setup/form_setup.h"
#include "systems/posting/editorial/form_setup/form_setup_words.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    FORM_SETUP_ARENA_BYTES = 8192,
    FORM_SETUP_TEXT_BYTES = 1024,
    FORM_SETUP_SENTENCE_BYTES = 896,
    FORM_SETUP_SETTING_KIND = 18,
    FORM_SETUP_REASON_OK = 0,
    FORM_SETUP_REASON_NOT_OWNER = 2,
    FORM_SETUP_REASON_BAD_ARGS = 3,
    FORM_SETUP_REASON_OUT_OF_RANGE = 5,
    FORM_SETUP_REASON_NOT_FOUND = 7,
    FORM_SETUP_REASON_DUPLICATE = 8,
    FORM_SETUP_REASON_NO_ZONE = 9,
    FORM_SETUP_REASON_BUSY = 10
};

typedef struct form_setup_scratch {
    _Alignas(16) unsigned char arena[FORM_SETUP_ARENA_BYTES];
    char text[FORM_SETUP_TEXT_BYTES];
    char sentence[FORM_SETUP_SENTENCE_BYTES];
} form_setup_scratch;

typedef struct form_setup_run {
    const call_request *call;
    ev_out *out;
    args_reader args;
    core_arena_t arena;
    core_buf_t text;
    core_buf_t sentence;
    form_setup_scratch *scratch;
    const posting_setup_state *owners;
    const posting_content_state *content;
    const drafting_state *drafting;
    const rules_state *rules;
    int64_t now_us;
} form_setup_run;

typedef struct form_setup_spec {
    core_str_t text;
    uint8_t outcome;
    uint8_t reason;
    uint8_t is_error;
    uint8_t reserved[5];
} form_setup_spec;

typedef struct form_setup_range {
    const char *name;
    uint64_t low;
    uint64_t high;
} form_setup_range;

typedef enum form_setup_got {
    FORM_SETUP_ABSENT = 0,
    FORM_SETUP_GIVEN = 1,
    FORM_SETUP_WRONG = 2
} form_setup_got;

void form_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
__attribute__((warn_unused_result)) bool form_setup_emit_route(ev_out *out, const editorial_route_form_set *event);
__attribute__((warn_unused_result)) bool form_setup_emit_account(ev_out *out, const editorial_channel_account *event);
__attribute__((warn_unused_result)) bool form_setup_emit_rule_set(ev_out *out, const editorial_rule_week_batch *event);
__attribute__((warn_unused_result)) bool form_setup_emit_route_story(ev_out *out, const editorial_route_story_set *event);
__attribute__((warn_unused_result)) unsigned char *form_setup_emit_image(ev_out *out, const editorial_image_form_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool form_setup_emit_audited(ev_out *out, const editorial_setup_audited *event);
__attribute__((warn_unused_result)) unsigned char *form_setup_emit_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const posting_setup_state *form_setup_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *form_setup_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *form_setup_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *form_setup_read_rules(const ev_view *view);

void form_setup_accept(const form_setup_run *run);
void form_setup_accept_text(const form_setup_run *run, const char *text);
void form_setup_refuse(const form_setup_run *run, uint8_t reason, const char *text);
void form_setup_missing(const form_setup_run *run, const char *text);
__attribute__((warn_unused_result)) bool form_setup_only(const form_setup_run *run, const char *const *names, uint8_t count);
__attribute__((warn_unused_result)) form_setup_got form_setup_number(const form_setup_run *run, const form_setup_range *range, uint64_t *value);

__attribute__((warn_unused_result)) const char *form_setup_read_form(form_setup_run *run, editorial_route_form_set *form);
__attribute__((warn_unused_result)) const char *form_setup_route_fits(form_setup_run *run, const editorial_route_form_set *form);
void form_setup_apply_route(form_setup_run *run);
void form_setup_apply_image(form_setup_run *run);
void form_setup_apply_account(form_setup_run *run);
void form_setup_apply_week_add(form_setup_run *run);
void form_setup_apply_week_remove(form_setup_run *run);
void form_setup_apply_story(form_setup_run *run);

#endif
