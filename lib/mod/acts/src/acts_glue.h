#ifndef LIB_MOD_ACTS_SRC_ACTS_GLUE_H
#define LIB_MOD_ACTS_SRC_ACTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/acts.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    ACTS_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ACTS_SLOT_AGREED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    ACTS_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    ACTS_SLOT_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    ACTS_SLOT_NOT_COUNTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    ACTS_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    ACTS_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6
};

__attribute__((warn_unused_result)) const acts_waiting *acts_read_waiting(const ev_view *view);
__attribute__((warn_unused_result)) const acts_clock *acts_read_clock(const ev_view *view);
__attribute__((warn_unused_result)) const people_members *acts_read_members(const ev_view *view);
__attribute__((warn_unused_result)) const people_teams *acts_read_teams(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_keys *acts_read_keys(const ev_view *view);
__attribute__((warn_unused_result)) bool acts_emit_ended(ev_out *out, const acts_ended *event);
__attribute__((warn_unused_result)) bool acts_emit_accepted(ev_out *out, const acts_accepted *event);
__attribute__((warn_unused_result)) bool acts_emit_not_counted(ev_out *out, const acts_not_counted *event);

void acts_on_asked(const ev_view *view, const ev_head *head, const acts_asked *event, ev_out *out);
void acts_on_agreed(const ev_view *view, const ev_head *head, const acts_agreed *event, ev_out *out);
void acts_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void acts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void acts_waiting_on_asked(acts_waiting *state, const ev_head *head, const acts_asked *event, ev_bytes tail);
void acts_waiting_on_accepted(acts_waiting *state, const ev_head *head, const acts_accepted *event);
void acts_waiting_on_ended(acts_waiting *state, const ev_head *head, const acts_ended *event);

void acts_clock_on_tick(acts_clock *state, const ev_head *head, const clock_tick *event);
void acts_clock_on_started(acts_clock *state, const ev_head *head, const ev_started *event);
void acts_clock_on_wake(acts_clock *state, const ev_head *head, const clock_wake *event);

#endif
