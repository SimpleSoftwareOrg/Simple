#ifndef LIB_MOD_MEMBERS_PEOPLE_BOOK_SRC_PEOPLE_BOOK_GLUE_H
#define LIB_MOD_MEMBERS_PEOPLE_BOOK_SRC_PEOPLE_BOOK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/members/people_book/people_book.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PEOPLE_BOOK_SLOT_OWNERS_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PEOPLE_BOOK_SLOT_OWNER_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PEOPLE_BOOK_SLOT_PERSON_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PEOPLE_BOOK_SLOT_PERSON_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PEOPLE_BOOK_SLOT_TEAM_JOINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    PEOPLE_BOOK_SLOT_TEAM_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    PEOPLE_BOOK_SLOT_INVITE_MADE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    PEOPLE_BOOK_SLOT_INVITE_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    PEOPLE_BOOK_SLOT_PERSON_SEALED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    PEOPLE_BOOK_SLOT_INVITE_SEALED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    PEOPLE_BOOK_SLOT_ACT_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    PEOPLE_BOOK_SLOT_ACT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    PEOPLE_BOOK_SLOT_ASK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    PEOPLE_BOOK_SLOT_KNOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    PEOPLE_BOOK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    PEOPLE_BOOK_SLOT_GONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    PEOPLE_BOOK_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    PEOPLE_BOOK_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17
};

enum { PEOPLE_BOOK_TOLD_AT_ONCE = EV_MAX_MOST, PEOPLE_BOOK_KNOWN_BYTES = sizeof(caller_known_sealed) };

__attribute__((warn_unused_result)) const people_members *people_book_read_members(const ev_view *view);
__attribute__((warn_unused_result)) const people_teams *people_book_read_teams(const ev_view *view);
__attribute__((warn_unused_result)) const people_invites *people_book_read_invites(const ev_view *view);
__attribute__((warn_unused_result)) const people_owners *people_book_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const people_agreed *people_book_read_agreed(const ev_view *view);
__attribute__((warn_unused_result)) const people_run *people_book_read_run(const ev_view *view);
__attribute__((warn_unused_result)) bool people_book_emit_owner_accepted(ev_out *out, const people_owner_accepted *event);
__attribute__((warn_unused_result)) bool people_book_emit_person_removed(ev_out *out, const people_person_removed *event);
__attribute__((warn_unused_result)) bool people_book_emit_team_joined(ev_out *out, const people_team_joined *event);
__attribute__((warn_unused_result)) bool people_book_emit_team_left(ev_out *out, const people_team_left *event);
__attribute__((warn_unused_result)) bool people_book_emit_invite_ended(ev_out *out, const people_invite_ended *event);
__attribute__((warn_unused_result)) bool people_book_emit_act_ended(ev_out *out, const acts_ended *event);
__attribute__((warn_unused_result)) bool people_book_emit_gone(ev_out *out, const caller_gone *event);
__attribute__((warn_unused_result)) bool people_book_emit_refused(ev_out *out, const caller_refused_sealed *event);
__attribute__((warn_unused_result)) unsigned char *people_book_emit_known(ev_out *out, const caller_known_sealed *event, uint32_t tail_bytes);

void people_book_on_owners_set(const ev_view *view, const ev_head *head, const people_owners_set *event, ev_out *out);
void people_book_on_owner_accepted(const ev_view *view, const ev_head *head, const people_owner_accepted *event, ev_out *out);
void people_book_on_person_added(const ev_view *view, const ev_head *head, const people_person_added *event, ev_out *out);
void people_book_on_person_removed(const ev_view *view, const ev_head *head, const people_person_removed *event, ev_out *out);
void people_book_on_team_joined(const ev_view *view, const ev_head *head, const people_team_joined *event, ev_out *out);
void people_book_on_invite_made(const ev_view *view, const ev_head *head, const people_invite_made *event, ev_out *out);
void people_book_on_person_sealed(const ev_view *view, const ev_head *head, const people_person_sealed *event, ev_out *out);
void people_book_on_invite_sealed(const ev_view *view, const ev_head *head, const people_invite_sealed *event, ev_out *out);
void people_book_on_act_accepted(const ev_view *view, const ev_head *head, const acts_accepted *event, ev_out *out);
void people_book_on_ask(const ev_view *view, const ev_head *head, const caller_ask_sealed *event, ev_out *out);
void people_book_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void people_book_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void people_book_members_on_owners_set(people_members *state, const ev_head *head, const people_owners_set *event, ev_bytes tail);
void people_book_members_on_owner_accepted(people_members *state, const ev_head *head, const people_owner_accepted *event);
void people_book_members_on_person_added(people_members *state, const ev_head *head, const people_person_added *event, ev_bytes tail);
void people_book_members_on_person_removed(people_members *state, const ev_head *head, const people_person_removed *event);
void people_book_members_on_person_sealed(people_members *state, const ev_head *head, const people_person_sealed *event, ev_bytes tail);

void people_book_teams_on_joined(people_teams *state, const ev_head *head, const people_team_joined *event);
void people_book_teams_on_left(people_teams *state, const ev_head *head, const people_team_left *event);

void people_book_invites_on_made(people_invites *state, const ev_head *head, const people_invite_made *event, ev_bytes tail);
void people_book_invites_on_ended(people_invites *state, const ev_head *head, const people_invite_ended *event);
void people_book_invites_on_sealed(people_invites *state, const ev_head *head, const people_invite_sealed *event, ev_bytes tail);

void people_book_owners_on_set(people_owners *state, const ev_head *head, const people_owners_set *event, ev_bytes tail);

void people_book_agreed_on_accepted(people_agreed *state, const ev_head *head, const acts_accepted *event);
void people_book_agreed_on_ended(people_agreed *state, const ev_head *head, const acts_ended *event);
void people_book_agreed_on_removed(people_agreed *state, const ev_head *head, const people_person_removed *event);
void people_book_agreed_on_tick(people_agreed *state, const ev_head *head, const clock_tick *event);

void people_book_run_on_owners_set(people_run *state, const ev_head *head, const people_owners_set *event, ev_bytes tail);
void people_book_run_on_known(people_run *state, const ev_head *head, const caller_known_sealed *event, ev_bytes tail);
void people_book_run_on_tick(people_run *state, const ev_head *head, const clock_tick *event);
void people_book_run_on_wake(people_run *state, const ev_head *head, const clock_wake *event);
void people_book_run_on_started(people_run *state, const ev_head *head, const ev_started *event);

#endif
