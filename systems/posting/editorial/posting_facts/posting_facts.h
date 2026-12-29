#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/post_stand/post_stand.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_sent/posting_sent.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posting_facts_state posting_facts_state;

typedef enum posting_approve_verdict {
    POSTING_APPROVE_NOT_ASKED = 0,
    POSTING_APPROVE_TAKES = 1,
    POSTING_APPROVE_REFUSES = 2
} posting_approve_verdict;

typedef struct posting_approve_ask {
    uint8_t marks[POSTS_CAP];
    uint32_t asked_count;
    uint32_t reserved;
    posting_ask_refuse_room room;
} posting_approve_ask;

typedef struct posting_view_order {
    uint64_t looked_at;
    int64_t post_rank[POSTS_CAP];
    int64_t pub_rank[PUBLICATIONS_CAP];
    int64_t alert_rank[POSTING_ALERTS_CAP];
    uint8_t post_told[POSTS_CAP];
    uint8_t post_waits[POSTS_CAP];
    uint8_t pub_waits[PUBLICATIONS_CAP];
    uint8_t draft_member[POSTING_ALERTS_CAP];
    posting_order_pages pages;
    posting_order_key page_keys[POSTING_ORDER_PAGE_MAX];
    posting_sent_room sent;
} posting_view_order;

typedef struct posting_view_facts {
    const posting_ask_access *access;
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const posting_alerts_state *alerts;
    const pub_marks_state *marks;
    const posting_content_state *content;
    const pub_follow_state *follow;
    const rules_state *rules;
    const week_batch_state *week_batch;
    const schedule_state *schedule;
    const posting_facts_state *messages;
    const posting_setup_state *owners;
    posting_view_order *order;
    posting_approve_ask *approve_ask;
    int64_t now_utc;
} posting_view_facts;

typedef struct posting_facts_missing {
    const uint8_t *post_id;
    lost_words_step step;
} posting_facts_missing;

typedef posting_answer_lines_labels posting_view_labels;

struct posting_facts_state {
    mail_waiting_for_posting summary;
};

_Static_assert(sizeof(posting_facts_state) == 16, "posting_facts_state is 16 bytes");

extern const ev_module posting_facts_module;

__attribute__((warn_unused_result)) bool posting_facts_rule_check(const void *context, const posts_entry *entry, lost_words_rule *rule);
__attribute__((warn_unused_result)) bool posting_facts_fill_rule_state(const posting_view_facts *facts, const posts_entry *entry, lost_words_rule *rule);
__attribute__((warn_unused_result)) post_known_books posting_facts_books(const posting_view_facts *facts);
__attribute__((warn_unused_result)) core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const uint8_t *post_id, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_facts_leaves_again(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_name_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

void posting_approve_reset(posting_approve_ask *ask);
__attribute__((warn_unused_result)) uint8_t posting_facts_may_approve(const posting_view_facts *facts, const posts_entry *entry);

void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *channel_label);
__attribute__((warn_unused_result)) bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc, const char *label);
void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

__attribute__((warn_unused_result)) bool posting_rows_can_be_corrected(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec);
__attribute__((warn_unused_result)) const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]);

__attribute__((warn_unused_result)) const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry);

__attribute__((warn_unused_result)) bool posting_facts_is_gone(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_facts_is_online(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);

__attribute__((warn_unused_result)) bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec);
void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);

void posting_facts_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
void posting_facts_put_unseen(posting_view_buf *buf, const posting_view_facts *facts);

__attribute__((warn_unused_result)) bool posting_facts_all_present(const posting_view_facts *facts);
__attribute__((warn_unused_result)) posting_when_plan posting_facts_proposal_of(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us,
                                                                                const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_is_near(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us,
                                                               const posts_entry *entry);

__attribute__((warn_unused_result)) bool posting_facts_all_days_quiet(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_day_turned_quiet(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_facts_is_too_long(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_long_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec);
__attribute__((warn_unused_result)) bool posting_facts_breaks_a_rule(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) uint8_t posting_facts_goes_no_more(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) bool posting_facts_corrects_by_hand(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) bool posting_facts_goes_out_on_a_quiet_day(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) bool posting_facts_waits_for_its_day(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_quiet_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_quiet_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place);

__attribute__((warn_unused_result)) bool posting_view_is_old_version(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                                                      const char *lead);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

__attribute__((warn_unused_result)) post_stand posting_facts_stand(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) posting_facts_missing posting_facts_missing_beside(const posting_view_facts *facts, const posts_entry *held);
__attribute__((warn_unused_result)) bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                                                      week_batch_counts *counts);
void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
__attribute__((warn_unused_result)) bool posting_facts_not_sent(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_goes_nowhere(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_lost_its_place(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_text_is_dropped(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_alerts_held_back(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_is_held_back(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_held_back(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_nowhere_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_is_lost_plan(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_order_key *item, const posting_when_plan *proposed,
                                posting_view_buf *buf);
__attribute__((warn_unused_result)) lost_words_step posting_facts_list_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_lacks_picture(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_lacks_part(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels);

__attribute__((warn_unused_result)) uint8_t posting_facts_send_gate(const posting_view_facts *facts, uint8_t channel);
void posting_facts_mark_unread(posting_view_buf *buf, const posting_view_facts *facts, uint8_t channel);

#endif
