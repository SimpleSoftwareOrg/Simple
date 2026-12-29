#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

__attribute__((warn_unused_result)) lost_words_step posting_facts_wait_stand_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_put_wait_stand(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_messages_on_summary(void *state, const ev_head *head, const mail_waiting_for_posting *event);
__attribute__((warn_unused_result)) bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_rows_is_event_news(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_text_ends(const posting_view_facts *facts, const posting_alert_record *record, uint8_t phase);
__attribute__((warn_unused_result)) bool posting_facts_text_is_moot(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_put_settle_first(posting_view_buf *buf, const posting_view_facts *facts,
                                                                        const posting_alert_record *record, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) post_stand posting_facts_stand_of_a_message(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_has_to_go(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_put_stand_reason(posting_view_buf *buf, const posting_view_facts *facts,
                                                                        const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_put_stand_action(posting_view_buf *buf, const posting_view_facts *facts,
                                                                        const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_put_week_action(posting_view_buf *buf, const posting_view_facts *facts,
                                                                       const posting_alert_record *record);
__attribute__((warn_unused_result)) lost_words_step posting_facts_gone_step(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) lost_words_step posting_facts_kept_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_deletion_step(const posting_view_facts *facts, const posting_alert_record *record);
void posting_facts_put_why_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
__attribute__((warn_unused_result)) lost_words_step posting_facts_missed_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) live_words_case posting_facts_live_case(const posting_view_facts *facts, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_facts_put_nowhere_change(posting_view_buf *buf, const posting_view_facts *facts,
                                                                          const posting_alert_record *record);
__attribute__((warn_unused_result)) lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_held_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_facts_put_held_action(posting_view_buf *buf, const posting_view_facts *facts,
                                                                       const posting_alert_record *record);
void posting_facts_put_held_reason(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_text_next(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_next(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_wait_step(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_hand_step(const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_need_wait(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                                 bool is_picture);
void posting_facts_put_not_sent_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_facts_put_not_sent_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_facts_not_sent_step(const posting_view_facts *facts, const posts_entry *entry);

void posting_facts_put_wait_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

#endif
