#ifndef SYSTEMS_HOUSE_CASES_CASES_AUDIT_SRC_CASES_AUDIT_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_AUDIT_SRC_CASES_AUDIT_GLUE_H

#include "systems/house/cases/cases_audit/cases_audit.h"

void cases_audit_book_on_viewed(cases_audit_book *state, const ev_head *head, const cases_viewed *event);
void cases_audit_book_on_media_seen(cases_audit_book *state, const ev_head *head, const cases_media_seen *event);
void cases_audit_book_on_step_refused(cases_audit_book *state, const ev_head *head, const ev_step_refused *event);

#endif
