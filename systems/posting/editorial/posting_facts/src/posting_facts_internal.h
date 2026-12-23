#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FACTS_SRC_POSTING_FACTS_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

void posting_facts_messages_on_summary(void *state, const ev_head *head, const mail_waiting_for_posting *event);

#endif
