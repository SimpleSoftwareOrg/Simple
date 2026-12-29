#ifndef LIB_MOD_STEPGUARD_SRC_STEPGUARD_GLUE_H
#define LIB_MOD_STEPGUARD_SRC_STEPGUARD_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/stepguard/catalog/stepguard_catalog.h"
#include "lib/mod/stepguard/stepguard.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    STEPGUARD_SLOT_MANY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    STEPGUARD_SLOT_QUIET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    STEPGUARD_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    STEPGUARD_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

__attribute__((warn_unused_result)) const stepguard_rule *stepguard_read_rule(const ev_view *view);
__attribute__((warn_unused_result)) const stepguard_counts *stepguard_read_counts(const ev_view *view);
__attribute__((warn_unused_result)) bool stepguard_emit_many(ev_out *out, const stepguard_many *event);
__attribute__((warn_unused_result)) bool stepguard_emit_quiet(ev_out *out, const stepguard_quiet *event);

__attribute__((warn_unused_result)) uint32_t stepguard_sum(uint32_t first, uint32_t second);
void stepguard_slot_add(stepguard_slot *slot, const stepguard_slot *more);
void stepguard_row_note(stepguard_counts *counts, const ev_step_refused *event);
__attribute__((warn_unused_result)) uint32_t stepguard_row_worst(const stepguard_slot *window);

void stepguard_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void stepguard_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void stepguard_counts_on_tick(stepguard_counts *state, const ev_head *head, const clock_tick *event);
void stepguard_counts_on_started(stepguard_counts *state, const ev_head *head, const ev_started *event);
void stepguard_counts_on_step_refused(stepguard_counts *state, const ev_head *head, const ev_step_refused *event);
void stepguard_counts_on_many(stepguard_counts *state, const ev_head *head, const stepguard_many *event);
void stepguard_counts_on_quiet(stepguard_counts *state, const ev_head *head, const stepguard_quiet *event);
void stepguard_counts_on_wake(stepguard_counts *state, const ev_head *head, const clock_wake *event);

#endif
