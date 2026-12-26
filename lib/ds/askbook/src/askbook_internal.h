#ifndef LIB_DS_ASKBOOK_SRC_ASKBOOK_INTERNAL_H
#define LIB_DS_ASKBOOK_SRC_ASKBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"

bool askbook_is_kind(askbook_kind kind);
bool askbook_is_open(const askbook_ask *ask);
bool askbook_is_due(const askbook_ask *ask, uint64_t time_s);
bool askbook_is_paper(const askbook_paper *paper);
bool askbook_same_key(const askbook_key *left, const askbook_key *right);
bool askbook_is_key(const askbook_key *key);
askbook_ask *askbook_row(askbook *book, const askbook_key *ask);
askbook_grant *askbook_narrowest(askbook *book, const askbook_question *question, uint64_t time_s);
void askbook_use(askbook *book, askbook_ask *ask, askbook_grant *grant);
void askbook_settle(askbook *book, askbook_ask *ask, const askbook_settlement *settlement);
void askbook_go_on(askbook *book, askbook_ask *ask, askbook_how how, uint64_t time_s);
askbook_rc askbook_enter(askbook *book, const askbook_fact *fact);
askbook_rc askbook_hear(askbook *book, const askbook_fact *fact);
askbook_rc askbook_hear_reply(askbook *book, const askbook_fact *fact);
askbook_rc askbook_overrule(askbook *book, const askbook_fact *fact);
askbook_rc askbook_take_back(askbook *book, const askbook_fact *fact);
askbook_rc askbook_end_by_silence(askbook *book, const askbook_fact *fact);
askbook_rc askbook_decide(askbook *book, const askbook_fact *fact);
askbook_rc askbook_renew_paper(askbook *book, const askbook_fact *fact);
askbook_rc askbook_withdraw(askbook *book, const askbook_fact *fact);
askbook_rc askbook_close_item(askbook *book, const askbook_fact *fact);
askbook_rc askbook_stop_version(askbook *book, const askbook_fact *fact);

#endif
