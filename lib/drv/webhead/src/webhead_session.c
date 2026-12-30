#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/webhead/src/webhead_parts.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/edge/sessioncheck/sessioncheck.h"
#include "lib/mod/members/catalog/members_catalog.h"

enum { ADDRESS_MAX = 254, ADDRESS_FIRST_BYTE = 33, ADDRESS_DELETE_BYTE = 127 };

static const int64_t second_us = INT64_C(1000000);

static bool time_known(int64_t now_utc) {
    return now_utc > 0 && now_utc <= (INT64_MAX - (second_us - 1)) / second_us;
}

static bool without_outside(const webhead_site *site) {
    return site->token.issuer.len == 0 && site->token.audience.len == 0;
}

static bool sessions_whole(const webhead_sessions *sessions) {
    return sessions != NULL && sessions->setup != NULL && sessions->setup->sessions != NULL && sessions->setup->members != NULL &&
           sessions->setup->used != NULL && sessions->address != NULL;
}

static bool address_sound(const webhead_room *room) {
    bool at_seen = false;
    if (room->len == 0 || room->len > ADDRESS_MAX || room->len > room->cap) return false;
    for (size_t index = 0; index < room->len; index++) {
        unsigned char byte = 0;
        memcpy(&byte, room->bytes + index, 1u);
        if (byte < ADDRESS_FIRST_BYTE || byte == ADDRESS_DELETE_BYTE) return false;
        at_seen = at_seen || byte == '@';
    }
    return at_seen;
}

static sessioncheck_field handed(const webhead_field *field) {
    return (sessioncheck_field){.value = webhead_text(field->value), .count = field->count};
}

static bool session_of(const webhead_fields *fields, const webhead_signer *signer, bool reading, sessioncheck_person *found) {
    sessioncheck_setup setup = *signer->sessions->setup;
    sessioncheck_request request = {.cookie = handed(&fields->field[WEBHEAD_FIELD_COOKIE]),
                                    .origin = handed(&fields->field[WEBHEAD_FIELD_ORIGIN]),
                                    .fetch_site = handed(&fields->field[WEBHEAD_FIELD_FETCH_SITE]),
                                    .reading = reading,
                                    .now_known = time_known(signer->now_utc)};
    setup.origin = signer->site->origin;
    if (request.now_known) request.now_us = signer->now_utc * second_us + (second_us - 1);
    return sessioncheck_run(&setup, &request, found);
}

static bool opened(const webhead_fields *fields, const webhead_signer *signer, bool reading, webhead_room *room) {
    const webhead_sessions *sessions = signer->sessions;
    sessioncheck_person found;
    if (!sessions_whole(sessions) || signer->scratch == NULL || signer->scratch_cap < EDGETOKEN_EMAIL_BYTES) return false;
    if (!session_of(fields, signer, reading, &found)) return false;
    if (!sessions->address(sessions->address_context, found.member, room)) return false;
    return address_sound(room);
}

static uint16_t same_person(const webhead_person *person, const webhead_room *room) {
    const unsigned char *bytes = NULL;
    core_str_t email = {.ptr = person->email, .len = person->email_len};
    if (person->viewer) return WEBHEAD_FORBIDDEN;
    memcpy(&bytes, &room->bytes, sizeof bytes);
    return webhead_equal_folded((webhead_bytes){.bytes = bytes, .len = room->len}, email) ? 0 : WEBHEAD_FORBIDDEN;
}

static uint16_t kept(webhead_person *person, const webhead_room *room) {
    if (room->len >= person->email_cap || !core_narrow_u16(room->len, &person->email_len)) return WEBHEAD_FORBIDDEN;
    memcpy(person->email, room->bytes, room->len);
    person->email[room->len] = '\0';
    return 0;
}

static void forgotten(webhead_person *person) {
    if (person->email_len > 0) memset(person->email, 0, person->email_len);
    webhead_nobody(person);
}

uint16_t webhead_sessions_status(const webhead_fields *fields, const webhead_signer *signer, bool reading, webhead_person *person) {
    const webhead_field *token = &fields->field[WEBHEAD_FIELD_TOKEN];
    bool has_token = !without_outside(signer->site) && token->count > 0;
    uint16_t status = has_token ? webhead_token_status(signer, token, reading, person) : 0;
    webhead_room room = {.cap = EDGETOKEN_EMAIL_BYTES - 1};
    if (status != 0) return status;
    memcpy(&room.bytes, &signer->scratch, sizeof room.bytes);
    if (opened(fields, signer, reading, &room)) {
        status = has_token ? same_person(person, &room) : kept(person, &room);
    } else {
        status = has_token ? 0 : WEBHEAD_UNAUTHORIZED;
    }
    if (signer->scratch != NULL) webhead_zero(signer->scratch, signer->scratch_cap);
    if (status != 0) forgotten(person);
    return status;
}

bool webhead_site_sound(const webhead_site *site, const webhead_sessions *sessions) {
    if (site == NULL || site->origin.len == 0) return false;
    if (sessions != NULL && !sessions_whole(sessions)) return false;
    if (edgetoken_config_ok(&site->token)) return true;
    return without_outside(site) && sessions_whole(sessions);
}
