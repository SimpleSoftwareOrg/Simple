#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"

typedef struct posting_ask_facts {
    const posting_ask_access *access;
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const rules_state *rules;
} posting_ask_facts;

typedef struct posting_ask_run {
    const call_request *call;
    posting_ask_facts facts;
    args_reader *reader;
    posting_ask_scratch *scratch;
    ev_out *out;
    uint8_t action;
    uint8_t pad[7];
} posting_ask_run;

typedef struct posting_ask_answer_spec {
    const uint8_t *post_id;
    const uint8_t *event_id;
    int64_t period_from_utc;
    int64_t period_to_utc;
    uint32_t revision;
    uint16_t count;
    uint16_t refused_count;
    uint8_t outcome;
    uint8_t audit_outcome;
    uint8_t reason;
    uint8_t has_blob;
    const char *tail;
    uint16_t tail_bytes;
    uint8_t reserved[2];
} posting_ask_answer_spec;

typedef struct posting_ask_batch_counts {
    uint16_t approved;
    uint16_t refused;
    uint16_t tail_used;
    uint8_t first_reason;
    uint8_t reserved;
} posting_ask_batch_counts;

void posting_ask_access_on_approver_set(posting_ask_access *access, const ev_head *head,
                                        const editorial_posting_approver_set *event);
void posting_ask_access_on_editor_set(posting_ask_access *access, const ev_head *head,
                                      const editorial_posting_editor_set *event);
void posting_ask_access_on_audited(posting_ask_access *access, const ev_head *head,
                                   const editorial_posting_audited *event);

void posting_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void posting_ask_on_posting_edit_blob(const ev_view *view, const ev_head *head,
                                      const editorial_posting_edit_blob *event, ev_out *out);

const posting_ask_access *posting_ask_read_access(const ev_view *view);
const posts_state *posting_ask_read_posts(const ev_view *view);
const publications_book *posting_ask_read_pubs(const ev_view *view);
const drafting_state *posting_ask_read_drafting(const ev_view *view);
const rules_state *posting_ask_read_rules(const ev_view *view);

bool posting_ask_emit_edit_blob(ev_out *out, const editorial_posting_edit_blob *event);
unsigned char *posting_ask_emit_edit_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
bool posting_ask_emit_approve_wanted(ev_out *out, const editorial_approve_wanted *event);
unsigned char *posting_ask_emit_reject_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
unsigned char *posting_ask_emit_withdraw_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
bool posting_ask_emit_follow_closed(ev_out *out, const editorial_pub_follow_closed *event);
bool posting_ask_emit_schedule_wanted(ev_out *out, const editorial_schedule_wanted *event);
unsigned char *posting_ask_emit_posting_answered(ev_out *out, const editorial_posting_answered *event,
                                                 uint32_t tail_bytes);
bool posting_ask_emit_posting_audited(ev_out *out, const editorial_posting_audited *event);
bool posting_ask_emit_desk_cleared(ev_out *out, const editorial_desk_cleared *event);

bool posting_ask_all_zero(const void *bytes, size_t len);
bool posting_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes);
void posting_ask_format_hex(const uint8_t *bytes, size_t len, char *out);
bool posting_ask_narrow_u16(size_t value, uint16_t *out);
bool posting_ask_narrow_u32(size_t value, uint32_t *out);
bool posting_ask_narrow_u8(uint64_t value, uint8_t *out);
void posting_ask_emit_reply(const posting_ask_run *run, const posting_ask_answer_spec *spec);
void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason);
uint8_t posting_ask_check_approve_one(const posting_ask_run *run, const posting_ask_pair *pair,
                                      editorial_approve_wanted *wanted, uint32_t *out_rev);
uint16_t posting_ask_cut_mask_of(const posting_ask_facts *facts, const posts_entry *entry);
uint16_t posting_ask_used_fields_of(const posting_ask_facts *facts, const posts_entry *entry,
                                    uint8_t *has_used);
uint8_t posting_ask_reason_from_rules(uint8_t rules_reason);
bool posting_ask_parse_images(const json_value_t *array, char out_images[EDITORIAL_IMAGES_BYTES],
                              uint8_t *out_count, uint8_t *out_reason);

void posting_ask_finish_edit(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                             const char *text);
bool posting_ask_edit_text_not_utf8(core_str_t args, core_arena_t *arena);

void posting_ask_do_waiting(const posting_ask_run *run);
void posting_ask_do_show(const posting_ask_run *run);
void posting_ask_do_where(const posting_ask_run *run);
void posting_ask_do_edit(const posting_ask_run *run);
void posting_ask_do_approve(const posting_ask_run *run);
void posting_ask_do_approve_period(const posting_ask_run *run);
void posting_ask_do_reject(const posting_ask_run *run);
void posting_ask_do_withdraw(const posting_ask_run *run);
void posting_ask_do_schedule(const posting_ask_run *run);
void posting_ask_do_alerts(const posting_ask_run *run);
void posting_ask_do_waiting_all(const posting_ask_run *run);
void posting_ask_do_clear(const posting_ask_run *run);

#endif
