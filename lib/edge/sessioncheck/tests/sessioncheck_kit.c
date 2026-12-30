#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

#include <stdlib.h>
#include <string.h>

const char sessioncheck_kit_origin[] = "https://factory.example";
const char sessioncheck_kit_signs_anna[] = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
const char sessioncheck_kit_signs_boris[] = "4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8";

typedef struct pattern_row {
    char mark;
    const char *text;
} pattern_row;

static const pattern_row patterns[] = {
    {'$', "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8"},
    {'&', "__Host-door=4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8"},
    {'@', sessioncheck_kit_signs_anna},
    {'#', sessioncheck_kit_signs_boris},
    {'~', "ZGVmZ2hpamtsbW5vcHFyc3R1dnd4eXp7fH1-f4CBgoM"}};

static const int64_t now_us = INT64_C(1800000000000000);
static const int64_t day_us = INT64_C(86400000000);
static const char address_anna[] = "anna@example.test";
static const char address_boris[] = "boris@example.test";
static const uint8_t digest_anna[PASSKEYS_DIGEST_BYTES] = {
    0x63, 0x0d, 0xcd, 0x29, 0x66, 0xc4, 0x33, 0x66, 0x91, 0x12, 0x54, 0x48, 0xbb, 0xb2, 0x5b, 0x4f,
    0xf4, 0x12, 0xa4, 0x9c, 0x73, 0x2d, 0xb2, 0xc8, 0xab, 0xc1, 0xb8, 0x58, 0x1b, 0xd7, 0x10, 0xdd};
static const uint8_t digest_boris[PASSKEYS_DIGEST_BYTES] = {
    0x94, 0x32, 0xc1, 0xa7, 0xd3, 0x43, 0xfc, 0xfa, 0xcb, 0x16, 0x4b, 0xdc, 0x44, 0xff, 0x71, 0xc1,
    0x28, 0x1c, 0x00, 0x48, 0x86, 0xb1, 0xc4, 0x28, 0x41, 0x90, 0x88, 0xd0, 0x6c, 0xd3, 0x56, 0x1a};

static sessioncheck_kit_world world_now;

int64_t sessioncheck_kit_now(void) { return now_us; }

int64_t sessioncheck_kit_day(void) { return day_us; }

static void session_used(void *context, uint32_t session) {
    sessioncheck_kit_world *world = context;
    world->used_calls++;
    world->used_session = session;
    if (!world->moves_end) {
        return;
    }
    for (uint32_t index = 0; index < world->sessions.count; index++) {
        passkeys_session *row = &world->sessions.rows[index];
        if (row->session == session) {
            row->until_us = world->request.now_us + SESSIONCHECK_LIFE_DAYS * day_us;
        }
    }
}

static void session_added(passkeys_sessions *sessions, passkeys_session row, const uint8_t digest[PASSKEYS_DIGEST_BYTES]) {
    row.until_us = now_us + SESSIONCHECK_LIFE_DAYS * day_us;
    memcpy(row.token_digest, digest, PASSKEYS_DIGEST_BYTES);
    sessions->rows[sessions->count] = row;
    sessions->count++;
    sessions->last = row.session;
}

static void member_added(people_members *members, uint32_t person, core_str_t address) {
    people_person *row = &members->rows[members->count];
    row->person = person;
    row->held = PEOPLE_SEALED;
    row->seal_version = SESSIONCHECK_KIT_SEAL_VERSION;
    memcpy(row->address, address.ptr, address.len);
    while (row->address_bytes < address.len) {
        row->address_bytes++;
    }
    members->count++;
    members->last = person;
}

static const char *pattern_text(char mark) {
    for (size_t index = 0; index < sizeof patterns / sizeof patterns[0]; index++) {
        if (patterns[index].mark == mark) {
            return patterns[index].text;
        }
    }
    return NULL;
}

size_t sessioncheck_kit_fill(const char *pattern, char room[SESSIONCHECK_KIT_ROOM]) {
    size_t len = 0;
    for (const char *place = pattern; *place != '\0'; place++) {
        const char *text = pattern_text(*place);
        size_t added = text == NULL ? 1u : strlen(text);
        if (len + added >= SESSIONCHECK_KIT_ROOM) {
            abort();
        }
        memcpy(room + len, text == NULL ? place : text, added);
        len += added;
    }
    room[len] = '\0';
    return len;
}

static void cookie_set(sessioncheck_kit_world *world, const char *pattern) {
    if (pattern == NULL) {
        world->request.cookie = sessioncheck_kit_field(NULL);
        return;
    }
    world->request.cookie.value = (core_str_t){world->cookie, sessioncheck_kit_fill(pattern, world->cookie)};
    world->request.cookie.count = 1;
}

static void people_added(sessioncheck_kit_world *world) {
    member_added(&world->members, SESSIONCHECK_KIT_ANNA, core_str_from_cstr(address_anna));
    member_added(&world->members, SESSIONCHECK_KIT_BORIS, core_str_from_cstr(address_boris));
}

sessioncheck_kit_world *sessioncheck_kit_fresh(void) {
    sessioncheck_kit_world *world = &world_now;
    memset(world, 0, sizeof *world);
    session_added(&world->sessions,
                  (passkeys_session){.session = SESSIONCHECK_KIT_SESSION_ANNA, .person = SESSIONCHECK_KIT_ANNA, .key = SESSIONCHECK_KIT_KEY_ANNA,
                                     .kind = PASSKEYS_BROWSER},
                  digest_anna);
    session_added(&world->sessions,
                  (passkeys_session){.session = SESSIONCHECK_KIT_SESSION_BORIS, .person = SESSIONCHECK_KIT_BORIS, .key = SESSIONCHECK_KIT_KEY_BORIS,
                                     .kind = PASSKEYS_WINDOW},
                  digest_boris);
    people_added(world);
    world->setup = (sessioncheck_setup){.sessions = &world->sessions, .members = &world->members,
                                        .origin = core_str_from_cstr(sessioncheck_kit_origin), .used = session_used,
                                        .used_context = world};
    world->request = (sessioncheck_request){.now_us = now_us, .now_known = true};
    cookie_set(world, "$");
    return world;
}

sessioncheck_field sessioncheck_kit_field(const char *text) {
    return (sessioncheck_field){.value = core_str_from_cstr(text), .count = text == NULL ? 0u : 1u};
}

static bool ran(sessioncheck_kit_world *world) {
    memset(&world->person, 1, sizeof world->person);
    return sessioncheck_run(&world->setup, &world->request, &world->person);
}

bool sessioncheck_kit_reads(sessioncheck_kit_world *world, const char *cookie) {
    cookie_set(world, cookie);
    world->request.reading = true;
    return ran(world);
}

bool sessioncheck_kit_writes(sessioncheck_kit_world *world, const char *origin, const char *fetch_site) {
    world->request.origin = sessioncheck_kit_field(origin);
    world->request.fetch_site = sessioncheck_kit_field(fetch_site);
    world->request.reading = false;
    return ran(world);
}

bool sessioncheck_kit_nobody(const sessioncheck_kit_world *world) {
    const sessioncheck_person *person = &world->person;
    bool no_text = person->member == NULL && person->address.ptr == NULL && person->address.len == 0;
    bool no_number = person->person == 0 && person->session == 0 && person->key == 0 && person->kind == 0;
    return no_text && no_number;
}
