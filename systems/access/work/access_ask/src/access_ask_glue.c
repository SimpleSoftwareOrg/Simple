#include <stddef.h>
#include <string.h>

#include "systems/access/work/access_ask/src/access_ask_glue.h"

static void access_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    access_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit access_ask_call_asked_emits[] = {
    {.kind = ACCESS_KIND_WORK_ANSWERED, .most = 1, .entry = &access_answered_entry},
    {.kind = ACCESS_KIND_ACTS_ASKED, .most = 1, .entry = &acts_asked_entry},
    {.kind = ACCESS_KIND_ACTS_ENDED, .most = 1, .entry = &acts_ended_entry},
    {.kind = ACCESS_KIND_MEMBERS_PERSON_REMOVED, .most = 1, .entry = &people_person_removed_entry},
    {.kind = ACCESS_KIND_MEMBERS_TEAM_LEFT, .most = 1, .entry = &people_team_left_entry},
    {.kind = ACCESS_KIND_MEMBERS_INVITE_ENDED, .most = 1, .entry = &people_invite_ended_entry},
    {.kind = ACCESS_KIND_PASSKEYS_REMOVED, .most = 1, .entry = &passkeys_removed_entry},
    {.kind = ACCESS_KIND_PASSKEYS_SESSION_ENDED, .most = 1, .entry = &passkeys_session_ended_entry},
    {.kind = ACCESS_KIND_KEYRING_OPENER_ASKED, .most = 1, .entry = &keyring_opener_asked_entry},
    {.kind = ACCESS_KIND_LOOKS_ASKED, .most = 1, .entry = &looks_asked_entry},
};

static const ev_handler access_ask_handlers[] = {
    {.kind = ACCESS_KIND_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = access_ask_thunk_call_asked, .emits = access_ask_call_asked_emits,
     .emit_count = sizeof access_ask_call_asked_emits / sizeof access_ask_call_asked_emits[0]},
};

static const ev_read access_ask_reads[] = {
    {.selector = "members.members", .bytes = sizeof(people_members)},
    {.selector = "members.owners", .bytes = sizeof(people_owners)},
    {.selector = "members.teams", .bytes = sizeof(people_teams)},
    {.selector = "members.invites", .bytes = sizeof(people_invites)},
    {.selector = "passkeys.keys", .bytes = sizeof(passkeys_keys)},
    {.selector = "passkeys.sessions", .bytes = sizeof(passkeys_sessions)},
    {.selector = "acts.waiting", .bytes = sizeof(acts_waiting)},
    {.selector = "keyring.openers", .bytes = sizeof(keyring_openers)},
    {.selector = "keyring.waiting", .bytes = sizeof(keyring_waiting)},
};

const ev_module access_ask_module = {
    .name = "work.access_ask",
    .handlers = access_ask_handlers,
    .handler_count = sizeof access_ask_handlers / sizeof access_ask_handlers[0],
    .reads = access_ask_reads,
    .read_count = sizeof access_ask_reads / sizeof access_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(access_ask_scratch),
};

const people_members *access_ask_read_members(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(people_members));
}

const people_owners *access_ask_read_owners(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(people_owners));
}

const people_teams *access_ask_read_teams(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(people_teams));
}

const people_invites *access_ask_read_invites(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(people_invites));
}

const passkeys_keys *access_ask_read_keys(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(passkeys_keys));
}

const passkeys_sessions *access_ask_read_sessions(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(passkeys_sessions));
}

const acts_waiting *access_ask_read_waiting(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(acts_waiting));
}

const keyring_openers *access_ask_read_openers(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(keyring_openers));
}

const keyring_waiting *access_ask_read_asked(const ev_view *view) {
    return ev_view_state(view, 8, sizeof(keyring_waiting));
}

bool access_ask_emit_acts_ended(ev_out *out, const acts_ended *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_ACTS_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_people_person_removed(ev_out *out, const people_person_removed *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_MEMBERS_PERSON_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_people_team_left(ev_out *out, const people_team_left *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_MEMBERS_TEAM_LEFT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_people_invite_ended(ev_out *out, const people_invite_ended *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_MEMBERS_INVITE_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_passkeys_removed(ev_out *out, const passkeys_removed *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_PASSKEYS_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_passkeys_session_ended(ev_out *out, const passkeys_session_ended *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_PASSKEYS_SESSION_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool access_ask_emit_looks_asked(ev_out *out, const looks_asked *event) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_LOOKS_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *access_ask_emit_access_answered(ev_out *out, const access_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_WORK_ANSWERED, ACCESS_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *access_ask_emit_acts_asked(ev_out *out, const acts_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_ACTS_ASKED, ACCESS_ASK_ACTS_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *access_ask_emit_keyring_opener_asked(ev_out *out, const keyring_opener_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ACCESS_KIND_KEYRING_OPENER_ASKED, ACCESS_ASK_OPENER_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
