#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_SRC_POSTING_SETUP_INTERNAL_H

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/foreign/posting_foreign.h"

enum {
    POSTING_SETUP_REASON_OK = 0, POSTING_SETUP_REASON_CALLER = 1, POSTING_SETUP_REASON_NOT_OWNER = 2,
    POSTING_SETUP_REASON_BAD_ARGS = 3, POSTING_SETUP_REASON_UNAVAILABLE = 4, POSTING_SETUP_REASON_OUT_OF_RANGE = 5,
    POSTING_SETUP_REASON_FULL = 6, POSTING_SETUP_REASON_NOT_FOUND = 7, POSTING_SETUP_REASON_DUPLICATE = 8,
    POSTING_SETUP_REASON_NO_ZONE = 9, POSTING_SETUP_ACTUAL_TOOLS = 10
};

typedef struct posting_setup_run {
    const call_request *call;
    ev_out *out;
    args_reader *reader;
    posting_setup_scratch *scratch;
    posting_setup_facts facts;
    int64_t now_us;
    uint16_t action;
    uint8_t setting, has_hash, value_hash[EDITORIAL_HASH_BYTES], pad[4];
} posting_setup_run;

typedef struct posting_setup_quiet { int32_t local_day; uint8_t channel, weekdays, reserved[2]; } posting_setup_quiet;
typedef struct posting_setup_audit_spec { uint8_t outcome, reason, is_error, reserved[5]; const char *text; } posting_setup_audit_spec;

void posting_setup_owners_on_added(void *state, const ev_head *head, const people_added *event, ev_bytes tail);
void posting_setup_owners_on_email_set(void *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void posting_setup_owners_on_removed(void *state, const ev_head *head, const people_removed *event);
void posting_setup_owners_on_owners_seeded(void *state, const ev_head *head, const people_owners_seeded *event, ev_bytes tail);
void posting_setup_owners_on_audited(void *state, const ev_head *head, const editorial_setup_audited *event);
void posting_setup_owners_on_notices_set(void *state, const ev_head *head, const editorial_notices_set *event);

void posting_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void posting_setup_on_setup_show_wanted(const ev_view *view, const ev_head *head, const editorial_setup_show_wanted *event, ev_out *out);

__attribute__((warn_unused_result)) const posting_setup_state *posting_setup_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const posting_ask_access *posting_setup_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posting_setup_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *posting_setup_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const schedule_state *posting_setup_read_schedule(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posting_setup_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *posting_setup_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const week_batch_state *posting_setup_read_week_batch(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_channel_set(ev_out *out, const editorial_channel_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_channel_desc(ev_out *out, const editorial_channel_desc *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_setup_emit_route_set(ev_out *out, const editorial_route_set *event);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_route_ids_set(ev_out *out, const editorial_route_ids_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_image_base_set(ev_out *out, const editorial_image_base_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_setup_emit_missed_limit_set(ev_out *out, const editorial_missed_limit_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_planning_window_set(ev_out *out, const editorial_planning_window_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_editor_set(ev_out *out, const editorial_posting_editor_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_approver_set(ev_out *out, const editorial_posting_approver_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_zone_set(ev_out *out, const editorial_rule_zone_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_cadence_set(ev_out *out, const editorial_rule_cadence_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_quiet_set(ev_out *out, const editorial_rule_quiet_date *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_quiet_rem(ev_out *out, const editorial_rule_quiet_date *event);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_rule_term_add(ev_out *out, const editorial_rule_term *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_rule_term_rem(ev_out *out, const editorial_rule_term *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_slot_set(ev_out *out, const editorial_rule_slot_set *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_rule_slot_rem(ev_out *out, const editorial_rule_slot_removed *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event);
__attribute__((warn_unused_result)) bool posting_setup_emit_setup_show_wanted(ev_out *out, const editorial_setup_show_wanted *event);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_setup_emit_io_blob_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) unsigned char *posting_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void posting_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error);
void posting_setup_finish(posting_setup_run *run, const posting_setup_audit_spec *spec);
void posting_setup_finish_first(posting_setup_run *run, const posting_setup_audit_spec *spec, const editorial_route_ids_set *item);
void posting_setup_finish_ahead(posting_setup_run *run, const posting_setup_audit_spec *spec, drafting_outlook look);
void posting_setup_finish_approver(posting_setup_run *run, const posting_setup_audit_spec *spec, uint32_t person);
void posting_setup_finish_quiet(posting_setup_run *run, const posting_setup_audit_spec *spec, const posting_setup_quiet *quiet);
void posting_setup_finish_cadence(posting_setup_run *run, const posting_setup_audit_spec *spec,
                                  const editorial_rule_cadence_set *item, bool prices_on);
void posting_setup_finish_term(posting_setup_run *run, const posting_setup_audit_spec *spec,
                               const uint8_t *term, uint8_t term_len);
void posting_setup_finish_fail(posting_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback);
void posting_setup_emit_audit(const posting_setup_run *run, uint8_t outcome, uint8_t reason);

void posting_setup_do_show(posting_setup_run *run); void posting_setup_do_channel(posting_setup_run *run);
void posting_setup_do_desc(posting_setup_run *run); void posting_setup_do_route(posting_setup_run *run);
void posting_setup_do_route_ids(posting_setup_run *run); void posting_setup_do_image_base(posting_setup_run *run);
void posting_setup_do_limits(posting_setup_run *run); void posting_setup_do_editors(posting_setup_run *run);
void posting_setup_do_approvers(posting_setup_run *run); void posting_setup_do_rule(posting_setup_run *run);

#endif
