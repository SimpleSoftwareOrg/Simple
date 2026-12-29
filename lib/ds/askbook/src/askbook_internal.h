#ifndef LIB_DS_ASKBOOK_SRC_ASKBOOK_INTERNAL_H
#define LIB_DS_ASKBOOK_SRC_ASKBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"

__attribute__((warn_unused_result)) bool askbook_is_kind(askbook_kind kind);
__attribute__((warn_unused_result)) bool askbook_is_open(const askbook_ask *ask);
__attribute__((warn_unused_result)) bool askbook_is_due(const askbook_ask *ask, uint64_t time_s);
__attribute__((warn_unused_result)) bool askbook_is_paper(const askbook_paper *paper);
__attribute__((warn_unused_result)) bool askbook_same_key(const askbook_key *left, const askbook_key *right);
__attribute__((warn_unused_result)) bool askbook_is_key(const askbook_key *key);
__attribute__((warn_unused_result)) askbook_ask *askbook_row(askbook *book, const askbook_key *ask);
__attribute__((warn_unused_result)) askbook_grant *askbook_narrowest(askbook *book, const askbook_question *question, uint64_t time_s);
void askbook_use(askbook *book, askbook_ask *ask, askbook_grant *grant);
void askbook_settle(askbook *book, askbook_ask *ask, const askbook_settlement *settlement);
void askbook_go_on(askbook *book, askbook_ask *ask, askbook_how how, uint64_t time_s);
__attribute__((warn_unused_result)) askbook_rc askbook_enter(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_hear(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_hear_reply(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_overrule(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_take_back(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_end_by_silence(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_decide(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_renew_paper(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_withdraw(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_close_item(askbook *book, const askbook_fact *fact);
__attribute__((warn_unused_result)) askbook_rc askbook_stop_version(askbook *book, const askbook_fact *fact);

#endif
