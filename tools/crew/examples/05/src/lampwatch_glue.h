#ifndef TOOLS_CREW_EXAMPLES_05_SRC_LAMPWATCH_GLUE_H
#define TOOLS_CREW_EXAMPLES_05_SRC_LAMPWATCH_GLUE_H

#include <stdbool.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "tools/crew/examples/02/lamp_catalog.h"
#include "tools/crew/examples/05/lampwatch.h"

const lampwatch_wait *lampwatch_read_wait(const ev_view *view);
bool lampwatch_emit_quiet(ev_out *out, const lamp_quiet *event);

void lampwatch_on_turned(const ev_view *view, const ev_head *head, const lamp_turned *event, ev_out *out);
void lampwatch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void lampwatch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void lampwatch_wait_on_turned(lampwatch_wait *state, const ev_head *head);
void lampwatch_wait_on_quiet(lampwatch_wait *state);
void lampwatch_wait_on_look(lampwatch_wait *state);
void lampwatch_wait_on_wake(lampwatch_wait *state, const clock_wake *event);

#endif
