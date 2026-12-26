#include <stddef.h>
#include <string.h>

#include "lib/mod/members/people_book/src/people_book_glue.h"

static void people_book_thunk_owners_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_owners_set event;
    memcpy(&event, payload, sizeof event);
    people_book_on_owners_set(view, head, &event, out);
}

static void people_book_thunk_owner_accepted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_owner_accepted event;
    memcpy(&event, payload, sizeof event);
    people_book_on_owner_accepted(view, head, &event, out);
}

static void people_book_thunk_person_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_person_added event;
    memcpy(&event, payload, sizeof event);
    people_book_on_person_added(view, head, &event, out);
}

static void people_book_thunk_person_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_person_removed event;
    memcpy(&event, payload, sizeof event);
    people_book_on_person_removed(view, head, &event, out);
}

static void people_book_thunk_team_joined(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_team_joined event;
    memcpy(&event, payload, sizeof event);
    people_book_on_team_joined(view, head, &event, out);
}

static void people_book_thunk_invite_made(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_invite_made event;
    memcpy(&event, payload, sizeof event);
    people_book_on_invite_made(view, head, &event, out);
}

static void people_book_thunk_person_sealed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_person_sealed event;
    memcpy(&event, payload, sizeof event);
    people_book_on_person_sealed(view, head, &event, out);
}

static void people_book_thunk_invite_sealed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_invite_sealed event;
    memcpy(&event, payload, sizeof event);
    people_book_on_invite_sealed(view, head, &event, out);
}

static void people_book_thunk_act_accepted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    people_book_on_act_accepted(view, head, &event, out);
}

static void people_book_thunk_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    caller_ask_sealed event;
    memcpy(&event, payload, sizeof event);
    people_book_on_ask(view, head, &event, out);
}

static void people_book_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    people_book_on_tick(view, head, &event, out);
}

static void people_book_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    people_book_on_started(view, head, &event, out);
}

static void people_book_members_thunk_owners_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_members_on_owners_set(state, head, &event, tail);
}

static void people_book_members_thunk_owner_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    people_owner_accepted event;
    memcpy(&event, payload, sizeof event);
    people_book_members_on_owner_accepted(state, head, &event);
}

static void people_book_members_thunk_person_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_person_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_members_on_person_added(state, head, &event, tail);
}

static void people_book_members_thunk_person_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_person_removed event;
    memcpy(&event, payload, sizeof event);
    people_book_members_on_person_removed(state, head, &event);
}

static void people_book_members_thunk_person_sealed(void *state, const ev_head *head, const unsigned char *payload) {
    people_person_sealed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_members_on_person_sealed(state, head, &event, tail);
}

static void people_book_teams_thunk_joined(void *state, const ev_head *head, const unsigned char *payload) {
    people_team_joined event;
    memcpy(&event, payload, sizeof event);
    people_book_teams_on_joined(state, head, &event);
}

static void people_book_teams_thunk_left(void *state, const ev_head *head, const unsigned char *payload) {
    people_team_left event;
    memcpy(&event, payload, sizeof event);
    people_book_teams_on_left(state, head, &event);
}

static void people_book_invites_thunk_made(void *state, const ev_head *head, const unsigned char *payload) {
    people_invite_made event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_invites_on_made(state, head, &event, tail);
}

static void people_book_invites_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    people_invite_ended event;
    memcpy(&event, payload, sizeof event);
    people_book_invites_on_ended(state, head, &event);
}

static void people_book_invites_thunk_sealed(void *state, const ev_head *head, const unsigned char *payload) {
    people_invite_sealed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_invites_on_sealed(state, head, &event, tail);
}

static void people_book_owners_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_owners_on_set(state, head, &event, tail);
}

static void people_book_agreed_thunk_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    people_book_agreed_on_accepted(state, head, &event);
}

static void people_book_agreed_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    people_book_agreed_on_ended(state, head, &event);
}

static void people_book_agreed_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_person_removed event;
    memcpy(&event, payload, sizeof event);
    people_book_agreed_on_removed(state, head, &event);
}

static void people_book_agreed_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    people_book_agreed_on_tick(state, head, &event);
}

static void people_book_run_thunk_owners_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_run_on_owners_set(state, head, &event, tail);
}

static void people_book_run_thunk_known(void *state, const ev_head *head, const unsigned char *payload) {
    caller_known_sealed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    people_book_run_on_known(state, head, &event, tail);
}

static void people_book_run_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    people_book_run_on_tick(state, head, &event);
}

static void people_book_run_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    people_book_run_on_wake(state, head, &event);
}

static void people_book_run_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    people_book_run_on_started(state, head, &event);
}

static const ev_entry *const people_book_slots[] = {
    &people_owners_set_entry, &people_owner_accepted_entry, &people_person_added_entry,
    &people_person_removed_entry, &people_team_joined_entry, &people_team_left_entry,
    &people_invite_made_entry, &people_invite_ended_entry, &people_person_sealed_entry,
    &people_invite_sealed_entry, &acts_accepted_entry, &acts_ended_entry,
    &caller_ask_sealed_entry, &caller_known_sealed_entry, &caller_refused_sealed_entry,
    &caller_gone_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit people_book_owners_set_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = PEOPLE_BOOK_TOLD_AT_ONCE, .entry = &caller_known_sealed_entry},
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_book_owner_accepted_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = 1, .entry = &caller_known_sealed_entry},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_REMOVED, .most = 1, .entry = &people_person_removed_entry},
};

static const ev_emit people_book_person_added_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .most = 1, .entry = &people_invite_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = 1, .entry = &caller_known_sealed_entry},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_REMOVED, .most = 1, .entry = &people_person_removed_entry},
};

static const ev_emit people_book_person_removed_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_TEAM_LEFT, .most = PEOPLE_TEAMS_PER_PERSON, .entry = &people_team_left_entry},
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .most = PEOPLE_INVITES_MOST, .entry = &people_invite_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_GONE, .most = 1, .entry = &caller_gone_entry},
};

static const ev_emit people_book_team_joined_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_TEAM_LEFT, .most = 1, .entry = &people_team_left_entry},
};

static const ev_emit people_book_invite_made_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .most = PEOPLE_INVITES_MOST + 1, .entry = &people_invite_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_book_person_sealed_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = 1, .entry = &caller_known_sealed_entry},
};

static const ev_emit people_book_invite_sealed_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .most = 1, .entry = &people_invite_ended_entry},
};

static const ev_emit people_book_act_accepted_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_ACT_ENDED, .most = 1, .entry = &acts_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_book_ask_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = 1, .entry = &caller_known_sealed_entry},
    {.kind = PEOPLE_BOOK_SLOT_REFUSED, .most = 1, .entry = &caller_refused_sealed_entry},
};

static const ev_emit people_book_tick_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .most = PEOPLE_INVITES_MOST, .entry = &people_invite_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .most = PEOPLE_BOOK_TOLD_AT_ONCE, .entry = &caller_known_sealed_entry},
    {.kind = PEOPLE_BOOK_SLOT_OWNER_ACCEPTED, .most = 1, .entry = &people_owner_accepted_entry},
    {.kind = PEOPLE_BOOK_SLOT_TEAM_JOINED, .most = 1, .entry = &people_team_joined_entry},
    {.kind = PEOPLE_BOOK_SLOT_ACT_ENDED, .most = 1, .entry = &acts_ended_entry},
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_book_started_emits[] = {
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler people_book_handlers[] = {
    {.kind = PEOPLE_BOOK_SLOT_OWNERS_SET, .least = sizeof(people_owners_set), .entry = &people_owners_set_entry,
     .handle = people_book_thunk_owners_set, .emits = people_book_owners_set_emits,
     .emit_count = sizeof people_book_owners_set_emits / sizeof people_book_owners_set_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_OWNER_ACCEPTED, .least = sizeof(people_owner_accepted), .entry = &people_owner_accepted_entry,
     .handle = people_book_thunk_owner_accepted, .emits = people_book_owner_accepted_emits,
     .emit_count = sizeof people_book_owner_accepted_emits / sizeof people_book_owner_accepted_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_ADDED, .least = sizeof(people_person_added), .entry = &people_person_added_entry,
     .handle = people_book_thunk_person_added, .emits = people_book_person_added_emits,
     .emit_count = sizeof people_book_person_added_emits / sizeof people_book_person_added_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_REMOVED, .least = sizeof(people_person_removed), .entry = &people_person_removed_entry,
     .handle = people_book_thunk_person_removed, .emits = people_book_person_removed_emits,
     .emit_count = sizeof people_book_person_removed_emits / sizeof people_book_person_removed_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_TEAM_JOINED, .least = sizeof(people_team_joined), .entry = &people_team_joined_entry,
     .handle = people_book_thunk_team_joined, .emits = people_book_team_joined_emits,
     .emit_count = sizeof people_book_team_joined_emits / sizeof people_book_team_joined_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_INVITE_MADE, .least = sizeof(people_invite_made), .entry = &people_invite_made_entry,
     .handle = people_book_thunk_invite_made, .emits = people_book_invite_made_emits,
     .emit_count = sizeof people_book_invite_made_emits / sizeof people_book_invite_made_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_SEALED, .least = sizeof(people_person_sealed), .entry = &people_person_sealed_entry,
     .handle = people_book_thunk_person_sealed, .emits = people_book_person_sealed_emits,
     .emit_count = sizeof people_book_person_sealed_emits / sizeof people_book_person_sealed_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_INVITE_SEALED, .least = sizeof(people_invite_sealed), .entry = &people_invite_sealed_entry,
     .handle = people_book_thunk_invite_sealed, .emits = people_book_invite_sealed_emits,
     .emit_count = sizeof people_book_invite_sealed_emits / sizeof people_book_invite_sealed_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_ACT_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry,
     .handle = people_book_thunk_act_accepted, .emits = people_book_act_accepted_emits,
     .emit_count = sizeof people_book_act_accepted_emits / sizeof people_book_act_accepted_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_ASK, .least = sizeof(caller_ask_sealed), .entry = &caller_ask_sealed_entry,
     .handle = people_book_thunk_ask, .emits = people_book_ask_emits,
     .emit_count = sizeof people_book_ask_emits / sizeof people_book_ask_emits[0]},
    {.kind = PEOPLE_BOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = people_book_thunk_tick, .emits = people_book_tick_emits,
     .emit_count = sizeof people_book_tick_emits / sizeof people_book_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = people_book_thunk_started, .emits = people_book_started_emits,
     .emit_count = sizeof people_book_started_emits / sizeof people_book_started_emits[0]},
};

static const ev_fold people_book_members_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_OWNERS_SET, .least = sizeof(people_owners_set), .entry = &people_owners_set_entry, .fold = people_book_members_thunk_owners_set},
    {.kind = PEOPLE_BOOK_SLOT_OWNER_ACCEPTED, .least = sizeof(people_owner_accepted),
     .entry = &people_owner_accepted_entry, .fold = people_book_members_thunk_owner_accepted},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_ADDED, .least = sizeof(people_person_added),
     .entry = &people_person_added_entry, .fold = people_book_members_thunk_person_added},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_REMOVED, .least = sizeof(people_person_removed),
     .entry = &people_person_removed_entry, .fold = people_book_members_thunk_person_removed},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_SEALED, .least = sizeof(people_person_sealed),
     .entry = &people_person_sealed_entry, .fold = people_book_members_thunk_person_sealed},
};

static const ev_fold people_book_teams_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_TEAM_JOINED, .least = sizeof(people_team_joined), .entry = &people_team_joined_entry, .fold = people_book_teams_thunk_joined},
    {.kind = PEOPLE_BOOK_SLOT_TEAM_LEFT, .least = sizeof(people_team_left), .entry = &people_team_left_entry, .fold = people_book_teams_thunk_left},
};

static const ev_fold people_book_invites_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_INVITE_MADE, .least = sizeof(people_invite_made), .entry = &people_invite_made_entry, .fold = people_book_invites_thunk_made},
    {.kind = PEOPLE_BOOK_SLOT_INVITE_ENDED, .least = sizeof(people_invite_ended), .entry = &people_invite_ended_entry, .fold = people_book_invites_thunk_ended},
    {.kind = PEOPLE_BOOK_SLOT_INVITE_SEALED, .least = sizeof(people_invite_sealed),
     .entry = &people_invite_sealed_entry, .fold = people_book_invites_thunk_sealed},
};

static const ev_fold people_book_owners_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_OWNERS_SET, .least = sizeof(people_owners_set), .entry = &people_owners_set_entry, .fold = people_book_owners_thunk_set},
};

static const ev_fold people_book_agreed_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_ACT_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry, .fold = people_book_agreed_thunk_accepted},
    {.kind = PEOPLE_BOOK_SLOT_ACT_ENDED, .least = sizeof(acts_ended), .entry = &acts_ended_entry, .fold = people_book_agreed_thunk_ended},
    {.kind = PEOPLE_BOOK_SLOT_PERSON_REMOVED, .least = sizeof(people_person_removed),
     .entry = &people_person_removed_entry, .fold = people_book_agreed_thunk_removed},
    {.kind = PEOPLE_BOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = people_book_agreed_thunk_tick},
};

static const ev_fold people_book_run_folds[] = {
    {.kind = PEOPLE_BOOK_SLOT_OWNERS_SET, .least = sizeof(people_owners_set), .entry = &people_owners_set_entry, .fold = people_book_run_thunk_owners_set},
    {.kind = PEOPLE_BOOK_SLOT_KNOWN, .least = sizeof(caller_known_sealed), .entry = &caller_known_sealed_entry, .fold = people_book_run_thunk_known},
    {.kind = PEOPLE_BOOK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = people_book_run_thunk_tick},
    {.kind = PEOPLE_BOOK_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = people_book_run_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = people_book_run_thunk_started},
};

static const ev_selector people_book_selectors[] = {
    {.name = "members.members", .offset = offsetof(people_book_state, members), .bytes = sizeof(people_members),
     .folds = people_book_members_folds, .fold_count = sizeof people_book_members_folds / sizeof people_book_members_folds[0]},
    {.name = "members.teams", .offset = offsetof(people_book_state, teams), .bytes = sizeof(people_teams),
     .folds = people_book_teams_folds, .fold_count = sizeof people_book_teams_folds / sizeof people_book_teams_folds[0]},
    {.name = "members.invites", .offset = offsetof(people_book_state, invites), .bytes = sizeof(people_invites),
     .folds = people_book_invites_folds, .fold_count = sizeof people_book_invites_folds / sizeof people_book_invites_folds[0]},
    {.name = "members.owners", .offset = offsetof(people_book_state, owners), .bytes = sizeof(people_owners),
     .folds = people_book_owners_folds, .fold_count = sizeof people_book_owners_folds / sizeof people_book_owners_folds[0]},
    {.name = "members.agreed", .offset = offsetof(people_book_state, agreed), .bytes = sizeof(people_agreed),
     .folds = people_book_agreed_folds, .fold_count = sizeof people_book_agreed_folds / sizeof people_book_agreed_folds[0]},
    {.name = "members.run", .offset = offsetof(people_book_state, run), .bytes = sizeof(people_run),
     .folds = people_book_run_folds, .fold_count = sizeof people_book_run_folds / sizeof people_book_run_folds[0]},
};

static const ev_read people_book_reads[] = {
    {.selector = "members.members", .bytes = sizeof(people_members)},
    {.selector = "members.teams", .bytes = sizeof(people_teams)},
    {.selector = "members.invites", .bytes = sizeof(people_invites)},
    {.selector = "members.owners", .bytes = sizeof(people_owners)},
    {.selector = "members.agreed", .bytes = sizeof(people_agreed)},
    {.selector = "members.run", .bytes = sizeof(people_run)},
};

const ev_module people_book_module = {
    .name = "members.book",
    .handlers = people_book_handlers,
    .handler_count = sizeof people_book_handlers / sizeof people_book_handlers[0],
    .reads = people_book_reads,
    .read_count = sizeof people_book_reads / sizeof people_book_reads[0],
    .selectors = people_book_selectors,
    .selector_count = sizeof people_book_selectors / sizeof people_book_selectors[0],
    .slots = people_book_slots,
    .slot_count = sizeof people_book_slots / sizeof people_book_slots[0],
    .state_bytes = sizeof(people_book_state),
    .scratch_bytes = sizeof(people_book_scratch),
};

const people_members *people_book_read_members(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(people_members));
}

const people_teams *people_book_read_teams(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(people_teams));
}

const people_invites *people_book_read_invites(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(people_invites));
}

const people_owners *people_book_read_owners(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(people_owners));
}

const people_agreed *people_book_read_agreed(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(people_agreed));
}

const people_run *people_book_read_run(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(people_run));
}

bool people_book_emit_owner_accepted(ev_out *out, const people_owner_accepted *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_OWNER_ACCEPTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_person_removed(ev_out *out, const people_person_removed *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_PERSON_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_team_joined(ev_out *out, const people_team_joined *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_TEAM_JOINED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_team_left(ev_out *out, const people_team_left *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_TEAM_LEFT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_invite_ended(ev_out *out, const people_invite_ended *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_INVITE_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_act_ended(ev_out *out, const acts_ended *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_ACT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_gone(ev_out *out, const caller_gone *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_GONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_book_emit_refused(ev_out *out, const caller_refused_sealed *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *people_book_emit_known(ev_out *out, const caller_known_sealed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_BOOK_SLOT_KNOWN, PEOPLE_BOOK_KNOWN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
