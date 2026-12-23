#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/correct_words/correct_words.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posting_ask_facts {
    const posting_ask_access *access;
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const rules_state *rules;
    const posting_content_state *content;
    const schedule_state *schedule;
    const week_batch_state *week_batch;
    const pub_follow_state *follow;
    const pub_marks_state *marks;
    const posting_alerts_state *alerts;
} posting_ask_facts;

typedef struct posting_ask_run {
    const call_request *call;
    int64_t now_us;
    uint64_t seq;
    posting_ask_facts facts;
    args_reader *reader;
    posting_ask_scratch *scratch;
    ev_out *out;
    uint8_t action;
    uint8_t pad[7];
} posting_ask_run;

enum { POSTING_ASK_SETTLED_MAX = 16 };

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

void posting_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void posting_ask_on_posting_edit_blob(const ev_view *view, const ev_head *head,
                                      const editorial_posting_edit_blob *event, ev_out *out);

const posting_ask_access *posting_ask_read_access(const ev_view *view);
const posts_state *posting_ask_read_posts(const ev_view *view);
const publications_book *posting_ask_read_pubs(const ev_view *view);
const drafting_state *posting_ask_read_drafting(const ev_view *view);
const rules_state *posting_ask_read_rules(const ev_view *view);
const posting_content_state *posting_ask_read_content(const ev_view *view);
const schedule_state *posting_ask_read_schedule(const ev_view *view);
const week_batch_state *posting_ask_read_week_batch(const ev_view *view);
const pub_follow_state *posting_ask_read_follow(const ev_view *view);

bool posting_ask_emit_edit_blob(ev_out *out, const editorial_posting_edit_blob *event);
unsigned char *posting_ask_emit_edit_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
bool posting_ask_emit_approve_wanted(ev_out *out, const editorial_approve_wanted *event);
unsigned char *posting_ask_emit_reject_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
unsigned char *posting_ask_emit_withdraw_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
unsigned char *posting_ask_emit_follow_op(ev_out *out, const editorial_pub_follow_op *event, uint32_t tail_bytes);
bool posting_ask_emit_follow_alert(ev_out *out, const editorial_pub_follow_alert *event);
bool posting_ask_emit_follow_closed(ev_out *out, const editorial_pub_follow_closed *event);
bool posting_ask_emit_pub_due_wanted(ev_out *out, const editorial_pub_due_wanted *event);
unsigned char *posting_ask_emit_pub_live(ev_out *out, const editorial_pub_live_report *event, uint32_t tail_bytes);
bool posting_ask_emit_pub_failed(ev_out *out, const editorial_pub_failed_report *event);
bool posting_ask_emit_schedule_wanted(ev_out *out, const editorial_schedule_wanted *event);
unsigned char *posting_ask_emit_posting_answered(ev_out *out, const editorial_posting_answered *event,
                                                 uint32_t tail_bytes);
bool posting_ask_emit_posting_audited(ev_out *out, const editorial_posting_audited *event);
bool posting_ask_emit_desk_cleared(ev_out *out, const editorial_desk_cleared *event);

void posting_ask_emit_reply(const posting_ask_run *run, const posting_ask_answer_spec *spec);
void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason);
void posting_ask_refuse_saying(const posting_ask_run *run, const uint8_t *post_id, uint8_t reason,
                               const posting_view_buf *words);
posting_when_place posting_ask_place_of(const posting_ask_facts *facts, const posts_entry *entry);
bool posting_ask_pictures_missing(const posting_ask_facts *facts, const posts_entry *entry, uint8_t *out_least);
void posting_ask_refuse_pictures(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
approval_words_post posting_ask_words_post(const posting_ask_run *run, const posts_entry *entry);
bool posting_ask_put_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead, posting_view_buf *words);
bool posting_ask_correction_is_lost(const posting_ask_run *run, const posts_entry *entry);
bool posting_ask_say_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead);
bool posting_ask_refuse_out_of_reach(const posting_ask_run *run, const posts_entry *entry, const char *lead);
uint8_t posting_ask_check_approve_one(const posting_ask_run *run, const posting_request_pair *pair,
                                      editorial_approve_wanted *wanted, uint32_t *out_rev);
uint8_t posting_ask_reason_from_rules(uint8_t rules_reason);

const publications_record *posting_ask_online(const posting_ask_run *run, const posts_entry *entry);
correct_words_case posting_ask_correction(const posting_ask_run *run, const posts_entry *entry);
bool posting_ask_edit_is_open(const posting_ask_run *run, const posts_entry *entry);
bool posting_ask_emit_post_stale(ev_out *out, const editorial_post_stale *event);
const pub_marks_state *posting_ask_read_marks(const ev_view *view);
const posting_alerts_state *posting_ask_read_alerts(const ev_view *view);
bool posting_ask_is_held(const posting_ask_run *run, const publications_record *record);
bool posting_ask_note_held(const posting_ask_run *run, const publications_record *record, resolve_words_deletion *told);
void posting_ask_put_held(const posting_ask_run *run, const publications_record *record, posting_view_buf *buf);
bool posting_ask_tell_held(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words);
void posting_ask_finish_edit(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                             const char *text);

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
void posting_ask_do_resolve(const posting_ask_run *run);
const uint8_t *posting_ask_unclear_pub(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_ask_refuse_lost_change(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_ask_refuse_lost_deletion(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_ask_close_on_word(const posting_ask_run *run, const publications_record *record);
uint32_t posting_ask_settle(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words);
bool posting_ask_refuse_unclear(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
