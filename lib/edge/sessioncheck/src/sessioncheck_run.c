#include "lib/edge/sessioncheck/sessioncheck.h"
#include "lib/edge/sessioncheck/src/sessioncheck_internal.h"
#include "lib/fmt/sha256/sha256.h"

static const char same_origin[] = "same-origin";
static const int64_t day_us = INT64_C(86400000000);

_Static_assert(PASSKEYS_DIGEST_BYTES == SHA256_BYTES, "a session is found by the SHA-256 of its token");

static bool digests_equal(const uint8_t left[SHA256_BYTES], const uint8_t right[SHA256_BYTES]) {
    uint32_t difference = 0;
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        uint32_t byte = left[index];
        byte ^= right[index];
        difference |= byte;
    }
    return difference == 0;
}

static const passkeys_session *session_with(const passkeys_sessions *sessions, const uint8_t digest[SHA256_BYTES]) {
    const passkeys_session *found = NULL;
    uint32_t count = sessions->count <= PASSKEYS_SESSIONS_MOST ? sessions->count : 0u;
    for (uint32_t index = 0; index < count; index++) {
        if (digests_equal(sessions->rows[index].token_digest, digest)) {
            found = &sessions->rows[index];
        }
    }
    return found;
}

static const passkeys_session *session_of(const passkeys_sessions *sessions, core_str_t cookie) {
    uint8_t token[SESSIONCHECK_TOKEN_BYTES] = {0};
    uint8_t digest[SHA256_BYTES] = {0};
    const passkeys_session *found = NULL;
    if (sessioncheck_token(cookie, token) && sha256_of(token, sizeof token, digest)) {
        found = session_with(sessions, digest);
    }
    sessioncheck_clear(token, sizeof token);
    return found;
}

static const people_person *member_of(const people_members *members, uint32_t person) {
    uint32_t count = members->count <= PEOPLE_MOST ? members->count : 0u;
    for (uint32_t index = 0; index < count; index++) {
        const people_person *member = &members->rows[index];
        if (member->person == person) {
            return member->address_bytes <= PEOPLE_ADDRESS_HELD_MOST ? member : NULL;
        }
    }
    return NULL;
}

static bool may_change(core_str_t own_origin, const sessioncheck_request *request) {
    core_str_t same = {same_origin, sizeof same_origin - 1u};
    if (own_origin.len == 0 || request->origin.count != 1u || request->fetch_site.count != 1u) {
        return false;
    }
    return core_str_eq(request->origin.value, own_origin) && core_str_eq(request->fetch_site.value, same);
}

static bool may_ask(const sessioncheck_setup *setup, const sessioncheck_request *request) {
    if (setup->sessions == NULL || setup->members == NULL || setup->used == NULL) {
        return false;
    }
    if (!request->now_known || request->now_us <= 0 || request->cookie.count != 1u) {
        return false;
    }
    return request->reading || may_change(setup->origin, request);
}

static void tell_used(const sessioncheck_setup *setup, const passkeys_session *session, int64_t now_us) {
    if (session->until_us - now_us <= (SESSIONCHECK_LIFE_DAYS - 1) * day_us) {
        setup->used(setup->used_context, session->session);
    }
}

static bool filled(const sessioncheck_setup *setup, const passkeys_session *session, sessioncheck_person *person) {
    const people_person *member = member_of(setup->members, session->person);
    if (member == NULL) {
        return false;
    }
    *person = (sessioncheck_person){.member = member, .address = {member->address, member->address_bytes},
                                    .person = session->person, .session = session->session, .key = session->key,
                                    .kind = session->kind};
    return true;
}

bool sessioncheck_run(const sessioncheck_setup *setup, const sessioncheck_request *request, sessioncheck_person *person) {
    const passkeys_session *session;
    *person = (sessioncheck_person){0};
    if (!may_ask(setup, request)) {
        return false;
    }
    session = session_of(setup->sessions, request->cookie.value);
    if (session == NULL || session->until_us <= request->now_us || !filled(setup, session, person)) {
        return false;
    }
    tell_used(setup, session, request->now_us);
    return true;
}
