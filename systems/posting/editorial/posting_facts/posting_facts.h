#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_POSTING_FACTS_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"

struct posting_facts_state {
    mail_waiting_for_posting summary;
};

_Static_assert(sizeof(posting_facts_state) == 16, "posting_facts_state is 16 bytes");

extern const ev_module posting_facts_module;

post_stand posting_facts_stand(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_has_begun(const posting_view_facts *facts, const publications_record *rec);
bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record);
void posting_facts_put_side(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
posting_facts_missing posting_facts_missing_beside(const posting_view_facts *facts, const posts_entry *held);
bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts);
bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]);
void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
bool posting_facts_not_sent(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_goes_nowhere(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_lost_its_place(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_only_the_place_changed(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_text_is_dropped(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_alerts_held_back(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_is_held_back(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_held_back(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_nowhere_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_refused(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_is_missed_post(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_is_lost_plan(const posting_view_facts *facts, const posts_entry *entry);
int64_t posting_view_wait_stamp(const posts_entry *entry);
void posting_view_fill_wait_row(const posting_view_facts *facts, const posting_order_key *item, const posting_when_plan *proposed,
                                posting_view_buf *buf);
lost_words_step posting_facts_list_step(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_lacks_picture(const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_lacks_part(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_put_need(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                           const posting_view_labels *labels);
bool posting_view_is_kept(const posting_view_facts *facts, const posts_entry *entry);

#endif
