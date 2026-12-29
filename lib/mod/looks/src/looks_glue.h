#ifndef LIB_MOD_LOOKS_SRC_LOOKS_GLUE_H
#define LIB_MOD_LOOKS_SRC_LOOKS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/looks/looks.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    LOOKS_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    LOOKS_SLOT_NOTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

__attribute__((warn_unused_result)) const looks_day *looks_read_day(const ev_view *view);
__attribute__((warn_unused_result)) const people_members *looks_read_members(const ev_view *view);
__attribute__((warn_unused_result)) bool looks_emit_noted(ev_out *out, const looks_noted *event);

void looks_on_asked(const ev_view *view, const ev_head *head, const looks_asked *event, ev_out *out);

void looks_day_on_asked(looks_day *state, const ev_head *head, const looks_asked *event);
void looks_day_on_noted(looks_day *state, const ev_head *head, const looks_noted *event);
void looks_day_on_step_refused(looks_day *state, const ev_head *head, const ev_step_refused *event);

#endif
