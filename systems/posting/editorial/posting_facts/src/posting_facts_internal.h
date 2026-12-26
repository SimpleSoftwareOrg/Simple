#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/post_stand/post_stand.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

void posting_facts_messages_on_summary(void *state, const ev_head *head, const mail_waiting_for_posting *event);
bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_is_double(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_is_event_news(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_rows_is_no_news(const posting_view_facts *facts, const posting_alert_record *record);
int64_t posting_rows_start_online(const posting_view_facts *facts, const posting_alert_record *record);
const uint8_t *posting_facts_lost_change(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
const char *posting_facts_unclear_words(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_facts_change_was_not_sent(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_event_is_hidden(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_facts_is_gone(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_text_ends(const posting_view_facts *facts, const posting_alert_record *record, uint8_t phase);
bool posting_facts_tells_withdrawal(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_text_is_moot(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_settle_shows(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_facts_put_settle_first(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record,
                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_facts_put_answer_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_put_answer_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_holds_a_new_post(const posting_view_facts *facts, const posts_entry *entry);
post_stand posting_facts_stand_of_a_message(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_has_to_go(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_put_stand_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_put_stand_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_put_week_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
lost_words_step posting_facts_gone_step(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_is_being_sent(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_kept_step(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_deletion_step(const posting_view_facts *facts, const posting_alert_record *record);
void posting_facts_put_why_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
bool posting_facts_goes_out_on_a_quiet_day(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_day_turned_quiet(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
lost_words_step posting_facts_quiet_step(void);
lost_words_step posting_facts_missed_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_quiet_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_nowhere_note(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
live_words_case posting_facts_live_case(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_put_nowhere_change(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
change_held_why posting_facts_held_deletion(const posting_view_facts *facts, const publications_record *rec);
change_held_why posting_facts_held_edit(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_put_unsent_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec,
                                  const char *label);
change_held_why posting_facts_held_send(const posting_view_facts *facts, const publications_record *rec);
bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec);
void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_held_step(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_put_held_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_facts_put_held_reason(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_text_next(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_next(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_wait_step(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry);
bool posting_facts_put_not_changed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_facts_put_need_wait(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 bool is_picture);
void posting_facts_put_name_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
const posting_alert_record *posting_facts_refused_of(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_not_sent_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_not_sent_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_not_sent_step(const posting_view_facts *facts, const posts_entry *entry);

#endif
