#include <stddef.h>

#include "lib/base/core/units.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static const int64_t session_us = (int64_t)PASSKEYS_SESSION_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

uint32_t passkeys_sessions_held(const passkeys_sessions *sessions) {
    return sessions->count < PASSKEYS_SESSIONS_MOST ? sessions->count : PASSKEYS_SESSIONS_MOST;
}

const passkeys_session *passkeys_session_of(const passkeys_sessions *sessions, uint32_t session) {
    uint32_t count = passkeys_sessions_held(sessions);
    if (session == 0u) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (sessions->rows[index].session == session) return &sessions->rows[index];
    }
    return NULL;
}

uint32_t passkeys_sessions_of(const passkeys_sessions *sessions, uint32_t person) {
    uint32_t count = passkeys_sessions_held(sessions);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (sessions->rows[index].person == person) found++;
    }
    return found;
}

bool passkeys_session_good(const passkeys_session *session, int64_t now_us) {
    return now_us != INT64_MIN && now_us < session->until_us;
}

int64_t passkeys_session_end(int64_t last_use_us) {
    return last_use_us > INT64_MAX - session_us ? INT64_MAX : last_use_us + session_us;
}

passkeys_answer passkeys_may_open(const passkeys_sessions *sessions, uint32_t person) {
    if (passkeys_sessions_held(sessions) < PASSKEYS_SESSIONS_MOST) return PASSKEYS_ALLOWED;
    return passkeys_sessions_of(sessions, person) > 0u ? PASSKEYS_ALLOWED : PASSKEYS_ALL_FULL;
}

passkeys_answer passkeys_may_end(const passkeys_sessions *sessions, uint32_t person, uint32_t session) {
    const passkeys_session *row = passkeys_session_of(sessions, session);
    return row != NULL && row->person == person ? PASSKEYS_ALLOWED : PASSKEYS_NOT_THEIRS;
}

uint32_t passkeys_other_session(const passkeys_sessions *sessions, const passkeys_session *own, uint32_t index) {
    uint32_t count = passkeys_sessions_held(sessions);
    uint32_t seen = 0;
    for (uint32_t place = 0; place < count; place++) {
        const passkeys_session *row = &sessions->rows[place];
        if (row->person != own->person || row->session == own->session) continue;
        if (seen == index) return row->session;
        seen++;
    }
    return 0;
}
