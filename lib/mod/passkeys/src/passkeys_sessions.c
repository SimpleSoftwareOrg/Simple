#include <string.h>

#include "lib/mod/passkeys/src/passkeys_glue.h"
#include "lib/mod/passkeys/src/passkeys_inner.h"

static uint32_t oldest_of(const passkeys_sessions *sessions, uint32_t person) {
    for (uint32_t index = 0; index < passkeys_sessions_held(sessions); index++) {
        if (sessions->rows[index].person == person) return sessions->rows[index].session;
    }
    return 0;
}

uint32_t passkeys_pushed_by(const passkeys_sessions *sessions, uint32_t person) {
    bool person_full = passkeys_sessions_of(sessions, person) >= PASSKEYS_SESSIONS_PER_PERSON;
    return person_full || sessions->count >= PASSKEYS_SESSIONS_MOST ? oldest_of(sessions, person) : 0u;
}

bool passkeys_opening_counts(const passkeys_sessions *sessions, const ev_head *head, const passkeys_session_opened *event) {
    if (event->session <= sessions->last || !ev_time_known(head) || event->until_us <= head->time_us) return false;
    return passkeys_may_open(sessions, event->person) == PASSKEYS_ALLOWED;
}

void passkeys_drop_session(passkeys_sessions *sessions, uint32_t session) {
    const passkeys_session *found = passkeys_session_of(sessions, session);
    uint32_t last = passkeys_sessions_held(sessions) - 1u;
    if (found == NULL) return;
    passkeys_session *row = &sessions->rows[found - sessions->rows];
    memmove(row, row + 1, (size_t)(&sessions->rows[last] - row) * sizeof *row);
    memset(&sessions->rows[last], 0, sizeof *row);
    sessions->count = last;
}

static int64_t end_after(int64_t asked_us, int64_t use_us) {
    int64_t latest = passkeys_session_end(use_us);
    return asked_us < latest ? asked_us : latest;
}

void passkeys_sessions_on_opened(passkeys_sessions *state, const ev_head *head, const passkeys_session_opened *event) {
    passkeys_session row = {.session = event->session, .person = event->person, .key = event->key, .kind = event->kind};
    bool counts = passkeys_opening_counts(state, head, event);
    if (event->session > state->last) state->last = event->session;
    if (!counts) return;
    passkeys_drop_session(state, passkeys_pushed_by(state, event->person));
    row.until_us = end_after(event->until_us, head->time_us);
    memcpy(row.token_digest, event->token_digest, sizeof row.token_digest);
    state->rows[state->count] = row;
    state->count++;
}

void passkeys_sessions_on_kept(passkeys_sessions *state, const ev_head *head, const passkeys_session_kept *event) {
    const passkeys_session *found = passkeys_session_of(state, event->session);
    int64_t until_us;
    if (found == NULL || !passkeys_session_good(found, head->time_us)) return;
    until_us = end_after(event->until_us, head->time_us);
    if (until_us > found->until_us) state->rows[found - state->rows].until_us = until_us;
}

void passkeys_sessions_on_ended(passkeys_sessions *state, const ev_head *head, const passkeys_session_ended *event) {
    (void)head;
    passkeys_drop_session(state, event->session);
}
