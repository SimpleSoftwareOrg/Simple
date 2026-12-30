#include "lib/edge/doorsign/doortalk.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

_Static_assert(PASSKEYS_DIGEST_BYTES == SHA256_BYTES, "a session is found by the SHA-256 of its token");

static uint32_t last_of(const doortalk_session *session) {
    uint32_t given = session->numbers->last_session;
    return given > session->sessions->last ? given : session->sessions->last;
}

bool doortalk_session_may(const doortalk_session *session) {
    return last_of(session) < UINT32_MAX &&
           passkeys_may_open(session->sessions, session->person) == PASSKEYS_ALLOWED;
}

void doortalk_session_open(const doortalk_session *session, doortalk_result *result) {
    passkeys_session_opened event = {.until_us = passkeys_session_end(session->now_us),
                                     .session = last_of(session) + 1u,
                                     .person = session->person,
                                     .key = session->key,
                                     .kind = PASSKEYS_BROWSER};
    if (!sha256_of(session->random, DOORTALK_RANDOM_BYTES, event.token_digest)) {
        doortalk_start(result);
        return;
    }
    session->numbers->last_session = event.session;
    doortalk_say(result, &passkeys_session_opened_entry, &event);
    if (result->event_count > 0) {
        result->token[doortalk_text(session->random, DOORTALK_RANDOM_BYTES, result->token)] = '\0';
    }
}
