#include "systems/access/work/access_ask/tests/access_ask_bench.h"

#include "lib/sim/testfit/testfit.h"

#include <stddef.h>
#include <string.h>

enum {
    AREA_BYTES = 4194304,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = CALL_REQUEST_BYTES + ACCESS_ASK_BENCH_TAIL_MAX + 16
};

typedef struct members_state {
    people_members members;
    people_owners owners;
    people_teams teams;
    people_invites invites;
} members_state;

typedef struct passkeys_state {
    passkeys_keys keys;
    passkeys_sessions sessions;
} passkeys_state;

typedef struct keyring_state {
    keyring_openers openers;
    keyring_waiting asked;
} keyring_state;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(access_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static access_ask_world world;
static members_state members_buf;
static passkeys_state passkeys_buf;
static acts_waiting acts_buf;
static keyring_state keyring_buf;
static evtest_kit kit;

static const ev_selector members_selectors[] = {
    {.name = "members.members", .offset = offsetof(members_state, members), .bytes = sizeof(people_members)},
    {.name = "members.owners", .offset = offsetof(members_state, owners), .bytes = sizeof(people_owners)},
    {.name = "members.teams", .offset = offsetof(members_state, teams), .bytes = sizeof(people_teams)},
    {.name = "members.invites", .offset = offsetof(members_state, invites), .bytes = sizeof(people_invites)},
};

static const ev_selector passkeys_selectors[] = {
    {.name = "passkeys.keys", .offset = offsetof(passkeys_state, keys), .bytes = sizeof(passkeys_keys)},
    {.name = "passkeys.sessions", .offset = offsetof(passkeys_state, sessions), .bytes = sizeof(passkeys_sessions)},
};

static const ev_selector acts_selectors[] = {
    {.name = "acts.waiting", .offset = 0, .bytes = sizeof(acts_waiting)},
};

static const ev_selector keyring_selectors[] = {
    {.name = "keyring.openers", .offset = offsetof(keyring_state, openers), .bytes = sizeof(keyring_openers)},
    {.name = "keyring.waiting", .offset = offsetof(keyring_state, asked), .bytes = sizeof(keyring_waiting)},
};

static const ev_module members_pretend = {.name = "members.pretend", .selectors = members_selectors,
                                          .selector_count = 4, .state_bytes = sizeof(members_state)};
static const ev_module passkeys_pretend = {.name = "passkeys.pretend", .selectors = passkeys_selectors,
                                           .selector_count = 2, .state_bytes = sizeof(passkeys_state)};
static const ev_module acts_pretend = {.name = "acts.pretend", .selectors = acts_selectors,
                                       .selector_count = 1, .state_bytes = sizeof(acts_waiting)};
static const ev_module keyring_pretend = {.name = "keyring.pretend", .selectors = keyring_selectors,
                                          .selector_count = 2, .state_bytes = sizeof(keyring_state)};

static const ev_instance instances[] = {
    {.module = &access_ask_module},
    {.module = &members_pretend, .state = &members_buf, .state_bytes = sizeof members_buf},
    {.module = &passkeys_pretend, .state = &passkeys_buf, .state_bytes = sizeof passkeys_buf},
    {.module = &acts_pretend, .state = &acts_buf, .state_bytes = sizeof acts_buf},
    {.module = &keyring_pretend, .state = &keyring_buf, .state_bytes = sizeof keyring_buf},
};

static const ev_subsystem subsystem = {
    .name = "work",
    .catalog = &access_work_catalog,
    .instances = instances,
    .instance_count = 5,
};

static void fill_person(uint32_t slot, uint32_t person, uint8_t owner, uint16_t digest_key) {
    people_person *row = &world.members.rows[slot];
    row->person = person;
    row->owner = owner;
    row->digest_key = digest_key;
    memset(row->address_digest, (int)person, PEOPLE_DIGEST_BYTES);
}

static void fill_people_and_owners(void) {
    world.members.count = 6;
    world.members.last = 70;
    fill_person(0, 1, 1, 1);
    fill_person(1, 2, 0, 1);
    fill_person(2, 3, 0, 1);
    fill_person(3, 4, 0, 2);
    fill_person(4, 5, 0, 1);
    fill_person(5, 70, 0, 1);
    world.owners.count = 3;
    world.owners.digest_key = 1;
    memset(world.owners.rows[0].address_digest, 1, PEOPLE_DIGEST_BYTES);
    memset(world.owners.rows[1].address_digest, 3, PEOPLE_DIGEST_BYTES);
    memset(world.owners.rows[2].address_digest, 4, PEOPLE_DIGEST_BYTES);
}

static void fill_teams_and_invites(void) {
    int64_t since = ACCESS_ASK_BENCH_T0 - ACCESS_ASK_BENCH_DAY;
    world.teams.count = 3;
    world.teams.rows[0] = (people_team_row){.since_us = since, .act = 900, .person = 2, .project = 70};
    world.teams.rows[1] = (people_team_row){.since_us = since, .act = 901, .person = 5, .project = 70};
    world.teams.rows[2] = (people_team_row){.since_us = since, .act = 902, .person = 5, .project = 80};
    world.invites.count = 2;
    world.invites.last = 6;
    world.invites.rows[0] = (people_invite){.until_us = ACCESS_ASK_BENCH_T0 + 6 * ACCESS_ASK_BENCH_DAY, .invite = 4};
    world.invites.rows[1] = (people_invite){.until_us = ACCESS_ASK_BENCH_T0, .invite = 6};
}

static void fill_keys_and_sessions(void) {
    int64_t until = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY;
    world.keys.count = 5;
    world.keys.last = 51;
    world.keys.rows[0] = (passkeys_key){.key = 10, .person = 1};
    world.keys.rows[1] = (passkeys_key){.key = 11, .person = 1};
    world.keys.rows[2] = (passkeys_key){.key = 20, .person = 2};
    world.keys.rows[3] = (passkeys_key){.key = 50, .person = 5};
    world.keys.rows[4] = (passkeys_key){.key = 51, .person = 5};
    world.sessions.count = 2;
    world.sessions.last = 9;
    world.sessions.rows[0] = (passkeys_session){.until_us = until, .session = 8, .person = 5, .key = 50};
    world.sessions.rows[1] = (passkeys_session){.until_us = until, .session = 9, .person = 1, .key = 10};
}

static void fill_openers_and_acts(void) {
    int64_t added = ACCESS_ASK_BENCH_T0 - ACCESS_ASK_BENCH_DAY;
    int64_t until = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY;
    world.openers.count = 3;
    world.openers.rows[0] = (keyring_opener){.added_us = added, .opener = 1, .machine = 12, .kind = KEYRING_MACHINE};
    world.openers.rows[1] = (keyring_opener){.added_us = added, .opener = 2, .machine = 0, .kind = KEYRING_PAPER};
    world.openers.rows[2] = (keyring_opener){.added_us = added, .opener = 4, .machine = 14, .kind = KEYRING_MACHINE};
    world.waiting.count = 4;
    world.waiting.rows[0] = (acts_open){.act = 500, .until_us = until, .reference = 77, .asker = 2, .whose = 2,
                                        .kind = ACTS_MONEY_LIMIT, .asker_class = ACTS_ASKER_PERSON,
                                        .asking_part = ACTS_PART_MONEY};
    world.waiting.rows[1] = (acts_open){.act = 502, .until_us = until, .reference = 78, .asker = 5, .whose = 70,
                                        .kind = ACTS_NEW_VERSION, .asker_class = ACTS_ASKER_AGENT,
                                        .asking_part = ACTS_PART_APPLICATION};
    world.waiting.rows[2] = (acts_open){.act = 503, .until_us = until, .person = 1, .kind = ACTS_MACHINE_OUT,
                                        .asking_part = ACTS_PART_KEYS};
    world.waiting.rows[3] = (acts_open){.act = 504, .until_us = ACCESS_ASK_BENCH_T0, .asker = 2, .kind = ACTS_DELETE,
                                        .asking_part = ACTS_PART_APPLICATION};
}

void access_ask_bench_reset(void) {
    memset(&world, 0, sizeof world);
    fill_people_and_owners();
    fill_teams_and_invites();
    fill_keys_and_sessions();
    fill_openers_and_acts();
}

static bool preset_world(void) {
    return evtest_kit_preset(&kit, "members.members", &world.members, sizeof world.members) == EVTEST_OK &&
           evtest_kit_preset(&kit, "members.owners", &world.owners, sizeof world.owners) == EVTEST_OK &&
           evtest_kit_preset(&kit, "members.teams", &world.teams, sizeof world.teams) == EVTEST_OK &&
           evtest_kit_preset(&kit, "members.invites", &world.invites, sizeof world.invites) == EVTEST_OK &&
           evtest_kit_preset(&kit, "passkeys.keys", &world.keys, sizeof world.keys) == EVTEST_OK &&
           evtest_kit_preset(&kit, "passkeys.sessions", &world.sessions, sizeof world.sessions) == EVTEST_OK &&
           evtest_kit_preset(&kit, "acts.waiting", &world.waiting, sizeof world.waiting) == EVTEST_OK &&
           evtest_kit_preset(&kit, "keyring.openers", &world.openers, sizeof world.openers) == EVTEST_OK &&
           evtest_kit_preset(&kit, "keyring.waiting", &world.asked, sizeof world.asked) == EVTEST_OK;
}

bool access_ask_bench_sync(void) {
    evtest_config config = {
        .system_name = "access",
        .subsystem = &subsystem,
        .module = "work.access_ask",
        .area = area,
        .area_bytes = sizeof area,
        .scratch = scratch,
        .scratch_bytes = sizeof scratch,
        .system_number = 1,
    };
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && preset_world();
}

bool access_ask_bench_open(void) {
    access_ask_bench_reset();
    return access_ask_bench_sync();
}

access_ask_world *access_ask_bench_world(void) {
    return &world;
}

evtest *access_ask_bench_get(void) {
    return &kit.bench;
}

call_request access_ask_bench_make(uint32_t person, uint8_t caller, uint16_t tool, uint32_t args_bytes) {
    call_request call = {
        .ticket = {.conn = 0x1122334455667788u, .person = person, .tool = tool, .caller = caller},
        .starts = 0x0102030405060708u,
        .address = {.system = 1, .slot = 1},
        .args_bytes = args_bytes,
    };
    return call;
}

evtest_rc access_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {
        .kind = ACCESS_KIND_CALL_ASKED,
        .len = CALL_REQUEST_BYTES + tail_bytes,
        .payload = sent,
        .time_us = ACCESS_ASK_BENCH_T0,
        .stored = stored,
    };
    if (tail_bytes > ACCESS_ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc access_ask_bench_call(uint32_t person, uint8_t caller, uint16_t tool, const char *json) {
    uint32_t length = testfit_u32(strlen(json));
    call_request call = access_ask_bench_make(person, caller, tool, length);
    return access_ask_bench_send(&call, json, length, false);
}

evtest_rc access_ask_bench_call_at(uint32_t person, uint16_t tool, const char *json, int64_t time_us) {
    uint32_t length = testfit_u32(strlen(json));
    call_request call = access_ask_bench_make(person, CALL_CALLER_PERSON, tool, length);
    evtest_event event = {
        .kind = ACCESS_KIND_CALL_ASKED,
        .len = CALL_REQUEST_BYTES + length,
        .payload = sent,
        .time_us = time_us,
    };
    if (length > ACCESS_ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memcpy(sent, &call, sizeof call);
    if (length > 0u) memcpy(sent + CALL_REQUEST_BYTES, json, length);
    return evtest_kit_deliver(&kit, &event);
}

bool access_ask_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

bool access_ask_bench_answer_at(uint32_t index, access_answered *out, const unsigned char **tail) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return false;
    if (head.kind != ACCESS_KIND_WORK_ANSWERED || head.len < sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    if (tail != NULL) *tail = payload + sizeof *out;
    return true;
}
