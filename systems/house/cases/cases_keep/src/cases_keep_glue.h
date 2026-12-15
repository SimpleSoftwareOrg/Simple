#ifndef SYSTEMS_HOUSE_CASES_CASES_KEEP_SRC_CASES_KEEP_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_KEEP_SRC_CASES_KEEP_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/foreign/house_foreign.h"

void cases_keep_book_on_case_set(cases_book *state, const ev_head *head, const cases_case_set *event, ev_bytes tail);
void cases_keep_book_on_access_set(cases_book *state, const ev_head *head, const cases_access_set *event);
void cases_keep_book_on_erased(cases_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail);
void cases_keep_book_on_started(cases_book *state, const ev_head *head, const ev_started *event);
void cases_keep_book_on_email_set(cases_book *state, const ev_head *head, const people_email_set *event);
void cases_keep_book_on_removed(cases_book *state, const ev_head *head, const people_removed *event);
void cases_keep_book_unapplied(cases_book *state);
void cases_keep_book_drop_person(cases_book *state, uint32_t person);
void cases_keep_text_on_case_set(cases_text *state, const ev_head *head, const cases_case_set *event, ev_bytes tail);
void cases_keep_text_on_erased(cases_text *state, const ev_head *head, const cases_erased *event, ev_bytes tail);

#endif
