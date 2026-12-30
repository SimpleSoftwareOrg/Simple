#include <stddef.h>
#include <string.h>

#include "systems/access/work/access_view/src/access_view_glue.h"

static void access_view_thunk_access_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    access_answered event;
    memcpy(&event, payload, sizeof event);
    access_view_on_access_answered(view, head, &event, out);
}

static void access_view_thunk_acts_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    access_view_on_acts_asked(view, head, &event, out);
}

static void access_view_thunk_looks_noted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    looks_noted event;
    memcpy(&event, payload, sizeof event);
    access_view_on_looks_noted(view, head, &event, out);
}

static void access_view_pending_thunk_access_answered(void *state, const ev_head *head, const unsigned char *payload) {
    access_answered event;
    memcpy(&event, payload, sizeof event);
    access_view_pending_on_access_answered(state, head, &event);
}

static void access_view_pending_thunk_opener_asked(void *state, const ev_head *head, const unsigned char *payload) {
    keyring_opener_asked event;
    memcpy(&event, payload, sizeof event);
    access_view_pending_on_opener_asked(state, head, &event);
}

static void access_view_pending_thunk_looks_asked(void *state, const ev_head *head, const unsigned char *payload) {
    looks_asked event;
    memcpy(&event, payload, sizeof event);
    access_view_pending_on_looks_asked(state, head, &event);
}

static void access_view_pending_thunk_acts_asked(void *state, const ev_head *head, const unsigned char *payload) {
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    access_view_pending_on_acts_asked(state, head, &event);
}

static void access_view_pending_thunk_looks_noted(void *state, const ev_head *head, const unsigned char *payload) {
    looks_noted event;
    memcpy(&event, payload, sizeof event);
    access_view_pending_on_looks_noted(state, head, &event);
}

static void access_view_taken_thunk_acts_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    acts_accepted event;
    memcpy(&event, payload, sizeof event);
    access_view_taken_on_acts_accepted(state, head, &event);
}

static void access_view_taken_thunk_team_left(void *state, const ev_head *head, const unsigned char *payload) {
    people_team_left event;
    memcpy(&event, payload, sizeof event);
    access_view_taken_on_team_left(state, head, &event);
}

static const ev_entry *const access_view_slots[] = {
    &access_answered_entry,
    &acts_asked_entry,
    &acts_accepted_entry,
    &people_team_left_entry,
    &keyring_opener_asked_entry,
    &looks_asked_entry,
    &looks_noted_entry,
    &call_reply_entry,
};

static const ev_emit access_view_reply_emits[] = {
    {.kind = ACCESS_VIEW_SLOT_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler access_view_handlers[] = {
    {.kind = ACCESS_VIEW_SLOT_ANSWERED, .least = sizeof(access_answered), .entry = &access_answered_entry,
     .handle = access_view_thunk_access_answered, .emits = access_view_reply_emits, .emit_count = 1},
    {.kind = ACCESS_VIEW_SLOT_ACTS_ASKED, .least = sizeof(acts_asked), .entry = &acts_asked_entry,
     .handle = access_view_thunk_acts_asked, .emits = access_view_reply_emits, .emit_count = 1},
    {.kind = ACCESS_VIEW_SLOT_LOOKS_NOTED, .least = sizeof(looks_noted), .entry = &looks_noted_entry,
     .handle = access_view_thunk_looks_noted, .emits = access_view_reply_emits, .emit_count = 1},
};

static const ev_fold access_view_pending_folds[] = {
    {.kind = ACCESS_VIEW_SLOT_ANSWERED, .least = sizeof(access_answered), .entry = &access_answered_entry,
     .fold = access_view_pending_thunk_access_answered},
    {.kind = ACCESS_VIEW_SLOT_OPENER_ASKED, .least = sizeof(keyring_opener_asked), .entry = &keyring_opener_asked_entry,
     .fold = access_view_pending_thunk_opener_asked},
    {.kind = ACCESS_VIEW_SLOT_LOOKS_ASKED, .least = sizeof(looks_asked), .entry = &looks_asked_entry,
     .fold = access_view_pending_thunk_looks_asked},
    {.kind = ACCESS_VIEW_SLOT_ACTS_ASKED, .least = sizeof(acts_asked), .entry = &acts_asked_entry,
     .fold = access_view_pending_thunk_acts_asked},
    {.kind = ACCESS_VIEW_SLOT_LOOKS_NOTED, .least = sizeof(looks_noted), .entry = &looks_noted_entry,
     .fold = access_view_pending_thunk_looks_noted},
};

static const ev_fold access_view_taken_folds[] = {
    {.kind = ACCESS_VIEW_SLOT_ACTS_ACCEPTED, .least = sizeof(acts_accepted), .entry = &acts_accepted_entry,
     .fold = access_view_taken_thunk_acts_accepted},
    {.kind = ACCESS_VIEW_SLOT_TEAM_LEFT, .least = sizeof(people_team_left), .entry = &people_team_left_entry,
     .fold = access_view_taken_thunk_team_left},
};

static const ev_selector access_view_selectors[] = {
    {.name = "work.pending", .offset = offsetof(access_view_state, pending), .bytes = sizeof(access_view_pending),
     .folds = access_view_pending_folds, .fold_count = sizeof access_view_pending_folds / sizeof access_view_pending_folds[0]},
    {.name = "work.taken", .offset = offsetof(access_view_state, taken), .bytes = sizeof(access_view_taken),
     .folds = access_view_taken_folds, .fold_count = sizeof access_view_taken_folds / sizeof access_view_taken_folds[0]},
};

static const ev_read access_view_reads[] = {
    {.selector = "members.members", .bytes = sizeof(people_members)},
    {.selector = "members.teams", .bytes = sizeof(people_teams)},
    {.selector = "members.invites", .bytes = sizeof(people_invites)},
    {.selector = "passkeys.keys", .bytes = sizeof(passkeys_keys)},
    {.selector = "passkeys.sessions", .bytes = sizeof(passkeys_sessions)},
    {.selector = "acts.waiting", .bytes = sizeof(acts_waiting)},
    {.selector = "keyring.keys", .bytes = sizeof(keyring_keys)},
    {.selector = "keyring.openers", .bytes = sizeof(keyring_openers)},
    {.selector = "work.pending", .bytes = sizeof(access_view_pending)},
    {.selector = "work.taken", .bytes = sizeof(access_view_taken)},
};

const ev_module access_view_module = {
    .name = "work.access_view",
    .handlers = access_view_handlers,
    .handler_count = sizeof access_view_handlers / sizeof access_view_handlers[0],
    .reads = access_view_reads,
    .read_count = sizeof access_view_reads / sizeof access_view_reads[0],
    .selectors = access_view_selectors,
    .selector_count = sizeof access_view_selectors / sizeof access_view_selectors[0],
    .slots = access_view_slots,
    .slot_count = sizeof access_view_slots / sizeof access_view_slots[0],
    .state_bytes = sizeof(access_view_state),
    .scratch_bytes = 0,
};

const people_members *access_view_read_members(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(people_members));
}

const people_teams *access_view_read_teams(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(people_teams));
}

const people_invites *access_view_read_invites(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(people_invites));
}

const passkeys_keys *access_view_read_keys(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(passkeys_keys));
}

const passkeys_sessions *access_view_read_sessions(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(passkeys_sessions));
}

const acts_waiting *access_view_read_waiting(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(acts_waiting));
}

const keyring_keys *access_view_read_book(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(keyring_keys));
}

const keyring_openers *access_view_read_openers(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(keyring_openers));
}

const access_view_pending *access_view_read_pending(const ev_view *view) {
    enum { row = 8 }; return ev_view_state(view, row, sizeof(access_view_pending));
}

const access_view_taken *access_view_read_taken(const ev_view *view) {
    enum { row = 9 }; return ev_view_state(view, row, sizeof(access_view_taken));
}

unsigned char *access_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ACCESS_VIEW_SLOT_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
