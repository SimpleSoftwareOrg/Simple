#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static const int64_t POSTING_VIEW_RANK_UNDATED = 1LL << 41;
static const int64_t POSTING_VIEW_RANK_ENDED = 1LL << 42;
static const int64_t POSTING_VIEW_RANK_HIDDEN = 1LL << 43;

typedef struct posting_facts_state {
    mail_waiting_for_posting summary;
} posting_facts_state;

typedef struct posting_view_order {
    int64_t post_rank[POSTS_CAP];
    int64_t pub_rank[PUBLICATIONS_CAP];
    int64_t alert_rank[POSTING_ALERTS_CAP];
    uint8_t post_missed[POSTS_CAP];
    uint8_t post_waits[POSTS_CAP];
    uint8_t pub_waits[PUBLICATIONS_CAP];
} posting_view_order;

typedef struct posting_view_facts {
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const posting_alerts_state *alerts;
    const pub_marks_state *marks;
    const posting_content_state *content;
    const pub_follow_state *follow;
    const rules_state *rules;
    const week_batch_state *week_batch;
    const posting_facts_state *messages;
    const posting_setup_state *owners;
    posting_view_order *order;
    int64_t now_utc;
} posting_view_facts;

typedef struct posting_view_wait_key {
    int64_t stamp_us;
    uint32_t slot;
    uint8_t is_pub;
    uint8_t active;
    uint8_t reserved[2];
    uint8_t item_id[EDITORIAL_ID_BYTES];
    int64_t rank;
} posting_view_wait_key;

_Static_assert(sizeof(posting_facts_state) == 16, "posting_facts_state is 16 bytes");

extern const ev_module posting_facts_module;

int64_t posting_names_rank(const posting_view_facts *facts, const posts_entry *entry, int64_t now_utc);
uint8_t posting_names_phase(const posting_view_facts *facts, const posts_entry *entry);
void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                               const char *channel_label);
bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc,
                               const char *label);
void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_over(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec);
bool posting_rows_alert_over(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record);
const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts);
bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]);
const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_view_append_held_reason(posting_view_buf *buf, const week_batch_counts *counts);
void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_failed_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end);
void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_view_wait_key *item, posting_view_buf *buf);

#endif
