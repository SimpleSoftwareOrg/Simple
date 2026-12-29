#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_SRC_POSTING_ASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/answer_fact/answer_fact.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/resolve_number/resolve_number.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/correct_words/correct_words.h"
#include "systems/posting/editorial/stands_now/stands_now.h"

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

typedef answer_fact_spec posting_ask_answer_spec;

typedef answer_fact_counts posting_ask_batch_counts;

void posting_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void posting_ask_on_posting_edit_blob(const ev_view *view, const ev_head *head,
                                      const editorial_posting_edit_blob *event, ev_out *out);

__attribute__((warn_unused_result)) const posting_ask_access *posting_ask_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *posting_ask_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *posting_ask_read_pubs(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *posting_ask_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posting_ask_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posting_ask_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const schedule_state *posting_ask_read_schedule(const ev_view *view);
__attribute__((warn_unused_result)) const week_batch_state *posting_ask_read_week_batch(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *posting_ask_read_follow(const ev_view *view);

__attribute__((warn_unused_result)) bool posting_ask_emit_post_stale(ev_out *out, const editorial_post_stale *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_names(ev_out *out, const editorial_post_names_set *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_edit_blob(ev_out *out, const editorial_posting_edit_blob *event);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_edit_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_ask_emit_approve_wanted(ev_out *out, const editorial_approve_wanted *event);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_reject_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_withdraw_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_follow_op(ev_out *out, const editorial_pub_follow_op *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_ask_emit_follow_alert(ev_out *out, const editorial_pub_follow_alert *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_follow_closed(ev_out *out, const editorial_pub_follow_closed *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_pub_due_wanted(ev_out *out, const editorial_pub_due_wanted *event);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_pub_live(ev_out *out, const editorial_pub_live_report *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_ask_emit_pub_failed(ev_out *out, const editorial_pub_failed_report *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_schedule_wanted(ev_out *out, const editorial_schedule_wanted *event);
__attribute__((warn_unused_result)) unsigned char *posting_ask_emit_posting_answered(ev_out *out, const editorial_posting_answered *event,
                                                                                     uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_ask_emit_posting_audited(ev_out *out, const editorial_posting_audited *event);
__attribute__((warn_unused_result)) bool posting_ask_emit_desk_cleared(ev_out *out, const editorial_desk_cleared *event);

void posting_ask_emit_reply(const posting_ask_run *run, const posting_ask_answer_spec *spec);
void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason);
void posting_ask_take_words(posting_ask_answer_spec *spec, const posting_view_buf *words);
void posting_ask_refuse_saying(const posting_ask_run *run, const uint8_t *post_id, uint8_t reason,
                               const posting_view_buf *words);
__attribute__((warn_unused_result)) posting_when_place posting_ask_place_of(const posting_ask_facts *facts, const posts_entry *entry);
void posting_ask_refuse_pictures(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) approval_words_post posting_ask_words_post_of(const posting_ask_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) schedule_choice_facts posting_ask_choice_facts(const posting_ask_run *run);
__attribute__((warn_unused_result)) correct_words_case posting_ask_correction_of(const posting_ask_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) uint8_t posting_ask_may_edit_flag(const posting_ask_run *run, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_ask_correction_lost_of(const posting_ask_facts *facts, const posting_content_approval *approval,
                                                                        const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_ask_say_approval(const posting_ask_run *run, const posts_entry *entry, const char *lead);
__attribute__((warn_unused_result)) const posting_ask_outlook *posting_ask_judge(const posting_ask_run *run, const posts_entry *entry);
__attribute__((warn_unused_result)) uint8_t posting_ask_check_pair(const posting_ask_run *run, const posting_request_pair *pair);
__attribute__((warn_unused_result)) answer_words_refusal posting_ask_refused_text(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                                  uint8_t reason);
__attribute__((warn_unused_result)) uint8_t posting_ask_gates(const posting_ask_run *run, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_ask_refuse_out_of_reach(const posting_ask_run *run, const posts_entry *entry, const char *lead);
__attribute__((warn_unused_result)) const pub_marks_state *posting_ask_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) const posting_alerts_state *posting_ask_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) change_held_facts posting_ask_held_facts(const posting_ask_run *run);
__attribute__((warn_unused_result)) const posting_when_promise *posting_ask_promise_of(const posting_ask_run *run, const goes_out_plan *plan);
__attribute__((warn_unused_result)) bool posting_ask_tell_held(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words);
void posting_ask_finish_edit(const posting_ask_run *run, const editorial_posting_edit_blob *event,
                             const char *text);

void posting_ask_do_waiting(const posting_ask_run *run);
void posting_ask_do_show(const posting_ask_run *run);
void posting_ask_do_where(const posting_ask_run *run);
void posting_ask_do_edit(const posting_ask_run *run);
__attribute__((warn_unused_result)) bool posting_ask_names_refused(const posting_ask_run *run, const posts_entry *entry, const posting_request_edit *input);
void posting_ask_do_approve(const posting_ask_run *run);
void posting_ask_do_approve_period(const posting_ask_run *run);
void posting_ask_do_reject(const posting_ask_run *run);
void posting_ask_do_withdraw(const posting_ask_run *run);
void posting_ask_do_schedule(const posting_ask_run *run);
void posting_ask_do_waiting_all(const posting_ask_run *run);
void posting_ask_do_clear(const posting_ask_run *run);
typedef struct posting_ask_unclear {
    const publications_record *record;
    const posts_entry *entry;
    posting_request_resolve request;
    resolve_words_case words;
    posting_view_buf buf;
    message_number number;
    const publications_record *owner;
    uint8_t service;
    uint8_t reserved[7];
} posting_ask_unclear;

void posting_ask_why_no(const posting_ask_run *run, posting_ask_unclear *item, resolve_words_no why, uint8_t reason);
void posting_ask_answer_settled(const posting_ask_run *run, const posting_ask_unclear *item);
__attribute__((warn_unused_result)) resolve_words_no posting_ask_read_number(const posting_ask_run *run, posting_ask_unclear *item, bool is_missing);
__attribute__((warn_unused_result)) bool posting_ask_emit_online(const posting_ask_run *run, const posting_ask_unclear *item, int64_t live_utc, bool bare);
void posting_ask_settle_clear(const posting_ask_run *run, posting_ask_unclear *item, resolve_words_no clear_why);
void posting_ask_do_resolve(const posting_ask_run *run);
__attribute__((warn_unused_result)) const uint8_t *posting_ask_unclear_pub(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_refuse_lost_change(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_refuse_lost_deletion(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_close_on_word(const posting_ask_run *run, const publications_record *record);
__attribute__((warn_unused_result)) uint32_t posting_ask_settle(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words);
__attribute__((warn_unused_result)) bool posting_ask_refuse_unclear(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
