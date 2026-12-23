#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

void posting_facts_messages_on_summary(void *state, const ev_head *head, const mail_waiting_for_posting *event);
bool posting_facts_left_online(const posting_view_facts *facts, const posting_alert_record *record);
bool posting_facts_is_double(const posting_view_facts *facts, const posting_alert_record *record);
int64_t posting_rows_start_online(const posting_view_facts *facts, const posting_alert_record *record);
lost_words_step posting_facts_first(const posting_view_facts *facts, const posts_entry *entry);
lost_words_step posting_facts_next(const posting_view_facts *facts, const posts_entry *entry);

#endif
