#ifndef SYSTEMS_HOUSE_CASES_CASES_DUE_SRC_CASES_DUE_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_DUE_SRC_CASES_DUE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/house/cases/cases_due/cases_due.h"

enum { CASES_DUE_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, CASES_DUE_RAISE_BYTES = 32 };

_Static_assert(sizeof(notify_raise) == CASES_DUE_RAISE_BYTES, "notify.raise is 32 bytes");

__attribute__((warn_unused_result)) const cases_due_book *cases_due_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const cases_book *cases_due_read_cases(const ev_view *view);
__attribute__((warn_unused_result)) const cases_people *cases_due_read_people(const ev_view *view);
__attribute__((warn_unused_result)) const cases_actions *cases_due_read_actions(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *cases_due_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);

void cases_due_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void cases_due_book_on_tick(cases_due_book *state, const ev_head *head, const clock_tick *event);
void cases_due_book_on_raise(cases_due_book *state, const ev_head *head, const notify_raise *event);

#endif
