#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_POST_FACTS_POSTING_POST_FACTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_POST_FACTS_POSTING_POST_FACTS_H

#include <stdbool.h>
#include <stdint.h>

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

enum { POSTING_VIEW_ROW_POST = 0, POSTING_VIEW_ROW_PUB = 1, POSTING_VIEW_ROW_HELD = 2 };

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

bool posting_facts_rule_check(const void *context, const posts_entry *entry, lost_words_rule *rule);
bool posting_facts_fill_rule_state(const posting_view_facts *facts, const posts_entry *entry, lost_words_rule *rule);
post_known_books posting_facts_books(const posting_view_facts *facts);
core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const uint8_t *post_id, uint8_t channel);
const publications_record *posting_facts_own_pub(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_leaves_again(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_name_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

void posting_approve_reset(posting_approve_ask *ask);
uint8_t posting_facts_may_approve(const posting_view_facts *facts, const posts_entry *entry);

int64_t posting_names_rank(const posting_view_facts *facts, const posts_entry *entry, int64_t now_utc);
uint8_t posting_names_phase(const posting_view_facts *facts, const posts_entry *entry);
void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                               const char *channel_label);
bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc,
                               const char *label);
void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

uint8_t posting_rows_phase_of(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_can_be_corrected(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_ahead(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec);
const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);

const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry);
const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry);

bool posting_facts_is_gone(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_facts_is_online(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry);
uint8_t posting_facts_withdrawn_for(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);

change_held_why posting_facts_held_deletion(const posting_view_facts *facts, const publications_record *rec);
change_held_why posting_facts_held_edit(const posting_view_facts *facts, const publications_record *rec);
change_held_why posting_facts_held_send(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec);
void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);

void posting_facts_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
void posting_facts_put_unseen(posting_view_buf *buf, const posting_view_facts *facts);

bool posting_facts_all_present(const posting_view_facts *facts);
posting_when_plan posting_facts_proposal_of(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us, const posts_entry *entry);
bool posting_facts_is_near(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us, const posts_entry *entry);
void posting_facts_put_follow(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);

bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint8_t posting_view_held_group(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_put_unsent_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec,
                                  const char *label);
bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]);

bool posting_facts_all_days_quiet(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_day_turned_quiet(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_facts_goes_out_on_a_quiet_day(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_waits_for_its_day(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_quiet_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_quiet_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_stands(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, stands_now_place place);

bool posting_view_is_old_version(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

#endif
