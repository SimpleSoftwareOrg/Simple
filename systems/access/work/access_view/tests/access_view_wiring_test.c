#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

typedef struct pretend_members_state {
    people_members members;
    people_teams teams;
    people_invites invites;
} pretend_members_state;

typedef struct pretend_passkeys_state {
    passkeys_keys keys;
    passkeys_sessions sessions;
} pretend_passkeys_state;

typedef struct pretend_acts_state {
    acts_waiting waiting;
} pretend_acts_state;

typedef struct pretend_keyring_state {
    keyring_keys keys;
    keyring_openers openers;
} pretend_keyring_state;

static const ev_selector pretend_members_selectors[] = {
    {.name = "members.members", .offset = offsetof(pretend_members_state, members), .bytes = sizeof(people_members)},
    {.name = "members.teams", .offset = offsetof(pretend_members_state, teams), .bytes = sizeof(people_teams)},
    {.name = "members.invites", .offset = offsetof(pretend_members_state, invites), .bytes = sizeof(people_invites)},
};

static const ev_selector pretend_passkeys_selectors[] = {
    {.name = "passkeys.keys", .offset = offsetof(pretend_passkeys_state, keys), .bytes = sizeof(passkeys_keys)},
    {.name = "passkeys.sessions", .offset = offsetof(pretend_passkeys_state, sessions), .bytes = sizeof(passkeys_sessions)},
};

static const ev_selector pretend_acts_selectors[] = {
    {.name = "acts.waiting", .offset = offsetof(pretend_acts_state, waiting), .bytes = sizeof(acts_waiting)},
};

static const ev_selector pretend_keyring_selectors[] = {
    {.name = "keyring.keys", .offset = offsetof(pretend_keyring_state, keys), .bytes = sizeof(keyring_keys)},
    {.name = "keyring.openers", .offset = offsetof(pretend_keyring_state, openers), .bytes = sizeof(keyring_openers)},
};

static const ev_module pretend_members_module = {
    .name = "members.pretend", .selectors = pretend_members_selectors, .selector_count = 3,
    .state_bytes = sizeof(pretend_members_state)};

static const ev_module pretend_passkeys_module = {
    .name = "passkeys.pretend", .selectors = pretend_passkeys_selectors, .selector_count = 2,
    .state_bytes = sizeof(pretend_passkeys_state)};

static const ev_module pretend_acts_module = {
    .name = "acts.pretend", .selectors = pretend_acts_selectors, .selector_count = 1,
    .state_bytes = sizeof(pretend_acts_state)};

static const ev_module pretend_keyring_module = {
    .name = "keyring.pretend", .selectors = pretend_keyring_selectors, .selector_count = 2,
    .state_bytes = sizeof(pretend_keyring_state)};

static const ev_bind access_view_binds[] = {
    {.slot = 0, .kind = ACCESS_KIND_WORK_ANSWERED},
    {.slot = 1, .kind = ACCESS_KIND_ACTS_ASKED},
    {.slot = 2, .kind = ACCESS_KIND_ACTS_ACCEPTED},
    {.slot = 3, .kind = ACCESS_KIND_MEMBERS_TEAM_LEFT},
    {.slot = 4, .kind = ACCESS_KIND_KEYRING_OPENER_ASKED},
    {.slot = 5, .kind = ACCESS_KIND_LOOKS_ASKED},
    {.slot = 6, .kind = ACCESS_KIND_LOOKS_NOTED},
    {.slot = 7, .kind = ACCESS_KIND_CALL_REPLY},
};

static pretend_members_state g_members;
static pretend_passkeys_state g_passkeys;
static pretend_acts_state g_acts;
static pretend_keyring_state g_keyring;
static access_view_state g_view_state;

static const ev_instance access_view_instances[] = {
    {.module = &pretend_members_module, .state = &g_members, .state_bytes = sizeof g_members},
    {.module = &pretend_passkeys_module, .state = &g_passkeys, .state_bytes = sizeof g_passkeys},
    {.module = &pretend_acts_module, .state = &g_acts, .state_bytes = sizeof g_acts},
    {.module = &pretend_keyring_module, .state = &g_keyring, .state_bytes = sizeof g_keyring},
    {.module = &access_view_module, .state = &g_view_state, .state_bytes = sizeof g_view_state,
     .binds = access_view_binds, .bind_count = 8},
};

static const ev_subsystem access_view_subsystem = {
    .name = "work", .catalog = &access_work_catalog, .instances = access_view_instances, .instance_count = 5};

enum { ACCESS_VIEW_WIRING_AREA = 2097152 };
static _Alignas(8) unsigned char g_area[ACCESS_VIEW_WIRING_AREA];
static evtest g_bench;

static void t_access_view_wires_into_access_work(ctest_t *test) {
    evwire_report report = {0};
    evtest_config config = {.system_name = "access", .subsystem = &access_view_subsystem,
                            .module = "work.access_view", .area = g_area, .area_bytes = sizeof g_area,
                            .system_number = 1};
    evtest_rc result = evtest_open(&g_bench, &config, &report);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_I64(test, result, EVTEST_OK);
}

CTEST_SUITE("access_view_wiring",
            {"access_view_wires_into_access_work", t_access_view_wires_into_access_work})
