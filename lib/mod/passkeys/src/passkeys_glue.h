#ifndef LIB_MOD_PASSKEYS_SRC_PASSKEYS_GLUE_H
#define LIB_MOD_PASSKEYS_SRC_PASSKEYS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/passkeys.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PASSKEYS_SLOT_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PASSKEYS_SLOT_USED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PASSKEYS_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PASSKEYS_SLOT_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PASSKEYS_SLOT_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    PASSKEYS_SLOT_KEPT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    PASSKEYS_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    PASSKEYS_SLOT_PERSON_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    PASSKEYS_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    PASSKEYS_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9
};

enum { PASSKEYS_LATE_MOST = EV_MAX_MOST };

__attribute__((warn_unused_result)) const passkeys_keys *passkeys_read_keys(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_sessions *passkeys_read_sessions(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_clock *passkeys_read_clock(const ev_view *view);
__attribute__((warn_unused_result)) bool passkeys_emit_removed(ev_out *out, const passkeys_removed *event);
__attribute__((warn_unused_result)) bool passkeys_emit_ended(ev_out *out, const passkeys_session_ended *event);

void passkeys_on_removed(const ev_view *view, const ev_head *head, const passkeys_removed *event, ev_out *out);
void passkeys_on_opened(const ev_view *view, const ev_head *head, const passkeys_session_opened *event, ev_out *out);
void passkeys_on_person_removed(const ev_view *view, const ev_head *head, const people_person_removed *event, ev_out *out);
void passkeys_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void passkeys_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void passkeys_keys_on_added(passkeys_keys *state, const ev_head *head, const passkeys_added *event, ev_bytes tail);
void passkeys_keys_on_used(passkeys_keys *state, const ev_head *head, const passkeys_used *event);
void passkeys_keys_on_refused(passkeys_keys *state, const ev_head *head, const passkeys_refused *event);
void passkeys_keys_on_removed(passkeys_keys *state, const ev_head *head, const passkeys_removed *event);

void passkeys_sessions_on_opened(passkeys_sessions *state, const ev_head *head, const passkeys_session_opened *event);
void passkeys_sessions_on_kept(passkeys_sessions *state, const ev_head *head, const passkeys_session_kept *event);
void passkeys_sessions_on_ended(passkeys_sessions *state, const ev_head *head, const passkeys_session_ended *event);

void passkeys_clock_on_tick(passkeys_clock *state, const ev_head *head, const clock_tick *event);
void passkeys_clock_on_started(passkeys_clock *state, const ev_head *head, const ev_started *event);
void passkeys_clock_on_wake(passkeys_clock *state, const ev_head *head, const clock_wake *event);

#endif
