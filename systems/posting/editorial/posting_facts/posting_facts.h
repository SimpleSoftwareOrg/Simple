#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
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
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_VIEW_GROUP_NONE = 0,
    POSTING_VIEW_GROUP_PICTURES = 1,
    POSTING_VIEW_GROUP_DRAFTS = 2,
    POSTING_VIEW_GROUP_STALE = 3,
    POSTING_VIEW_GROUP_HELD = 4,
    POSTING_VIEW_GROUP_WAITS = 5,
    POSTING_VIEW_GROUP_UNKNOWN = 6,
    POSTING_VIEW_GROUP_PACKS = 7,
    POSTING_VIEW_GROUP_STOPPED = 8,
    POSTING_VIEW_GROUP_MISSED = 9,
    POSTING_VIEW_GROUP_LOST = 10,
    POSTING_VIEW_GROUP_FAILED = 11,
    POSTING_VIEW_GROUP_NO_TIME = 12,
    POSTING_VIEW_GROUP_BEGUN = 13,
    POSTING_VIEW_GROUP_KEPT = 14,
    POSTING_VIEW_GROUP_NOWHERE = 15,
    POSTING_VIEW_GROUP_PAUSED = 16,
    POSTING_VIEW_GROUP_HELD_BACK = 17,
    POSTING_VIEW_GROUP_DISABLED = 18,
    POSTING_VIEW_GROUPS = 19
};

enum { POSTING_VIEW_ROW_POST = 0, POSTING_VIEW_ROW_PUB = 1, POSTING_VIEW_ROW_HELD = 2 };

typedef struct posting_facts_state {
    mail_waiting_for_posting summary;
} posting_facts_state;

typedef struct posting_view_order {
    int64_t post_rank[POSTS_CAP];
    int64_t pub_rank[PUBLICATIONS_CAP];
    int64_t alert_rank[POSTING_ALERTS_CAP];
    uint8_t post_told[POSTS_CAP];
    uint8_t post_waits[POSTS_CAP];
    uint8_t pub_waits[PUBLICATIONS_CAP];
    uint8_t draft_member[POSTING_ALERTS_CAP];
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
    const schedule_state *schedule;
    const posting_facts_state *messages;
    const posting_setup_state *owners;
    posting_view_order *order;
    int64_t now_utc;
} posting_view_facts;

typedef struct posting_facts_missing {
    const uint8_t *post_id;
    lost_words_step step;
} posting_facts_missing;

typedef struct posting_view_labels {
    const char *why;
    const char *step;
    const char *end;
    bool is_show;
} posting_view_labels;

_Static_assert(sizeof(posting_facts_state) == 16, "posting_facts_state is 16 bytes");

extern const ev_module posting_facts_module;

int64_t posting_names_rank(const posting_view_facts *facts, const posts_entry *entry, int64_t now_utc);
uint8_t posting_names_phase(const posting_view_facts *facts, const posts_entry *entry);
void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                               const char *channel_label);
bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc,
                               const char *label);
void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_ahead(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry);
bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec);
bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record);
const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
posting_facts_missing posting_facts_missing_beside(const posting_view_facts *facts, const posts_entry *held);
bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts);
bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]);
const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item);
bool posting_view_is_watched(const posting_view_facts *facts, uint8_t channel);
void posting_view_put_unseen(posting_view_buf *buf, const posting_view_facts *facts);
void posting_view_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_goes_nowhere(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_only_the_place_changed(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_text_is_dropped(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_alerts_held_back(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_is_held_back(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_held_back(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_held_back_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_nowhere_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_nowhere_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_is_leaving(const posting_view_facts *facts, const publications_record *rec);
void posting_view_put_leaving_alert(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
uint8_t posting_view_held_group(const posting_view_facts *facts, const publications_record *rec);
bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_failed_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end);
core_str_t posting_facts_typed_number(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
uint8_t posting_facts_withdrawn_for(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
pub_follow_next posting_facts_next_change(const posting_view_facts *facts, const posts_entry *entry);
/* What changed in the week of a hand-written post since its text: the lead, then one part for each change. */
bool posting_facts_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id,
                            const char *lead);
void posting_facts_put_week_left_out(posting_view_buf *buf, const posting_view_facts *facts);
void posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_is_lost_plan(const posting_view_facts *facts, const posts_entry *entry);
int64_t posting_view_wait_stamp(const posts_entry *entry);
void posting_view_put_proposed(posting_view_buf *buf, const posting_when_plan *plan);
void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_order_key *item, const posting_when_plan *proposed,
                                posting_view_buf *buf);
const uint8_t *posting_view_event_of(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_view_lacks_picture(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_lacks_part(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels);
bool posting_view_is_kept(const posting_view_facts *facts, const posts_entry *entry);

#endif
