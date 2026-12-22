#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DESK_LANDMARK_SITE = 1,
    DESK_LANDMARK_HASH_SEED = 17,
    DESK_LANDMARK_CODE = 4
};

static desk_sys_kit landmark_kit;
static desk_sys_kit landmark_control_kit;
static desk_sys_kit landmark_local_kit;
static _Alignas(8) unsigned char landmark_pack[4096];
static _Alignas(8) unsigned char landmark_control_pack[4096];
static run_state landmark_run_a;
static run_state landmark_run_b;
static verify_state landmark_verify_a;
static verify_state landmark_verify_b;
static evidence_state landmark_evidence_a;
static evidence_state landmark_evidence_b;

static bool landmark_load_playbook(desk_sys_kit *kit, unsigned char *pack) {
    work_playbook_loaded header = {0};
    work_step step;
    uint32_t bytes;
    memset(&step, 0, sizeof step);
    step.kind = WORK_STEP_WAIT;
    step.flags = WORK_STEP_FLAG_LANDMARK;
    step.question_code = WORK_QID_SESSION_ALIVE;
    step.cap_ticks = 10u;
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, DESK_LANDMARK_HASH_SEED);
    header.wait_budget_ticks = 100u;
    header.step_cap = 16u;
    header.step_count = 1u;
    header.gate_step = 0u;
    bytes = run_pack_playbook(&header, &step, pack, 4096u);
    return bytes != 0u && desk_sys_kit_step(kit, WORK_PLAYBOOK_LOADED, pack, bytes);
}

static bool landmark_setup_kit(desk_sys_kit *kit, unsigned char *pack) {
    guest_console_settings_set settings = {.probe_limit_ticks = 10u, .rest_ticks = 0u};
    guest_console_landmark_set site = {0};
    guest_console_probed probe = {.probe_time_us = INT64_C(1700000000000000),
                                  .status = GUEST_CONSOLE_PROBE_FREE};
    if (!desk_sys_kit_open(kit)) return false;
    if (!desk_sys_kit_configure_guest(kit, 32u, 5u, 2u)) return false;
    if (!landmark_load_playbook(kit, pack)) return false;
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_SETTINGS_SET, &settings, sizeof settings)) return false;
    site.landmark_code = DESK_LANDMARK_CODE;
    site.site_id = DESK_LANDMARK_SITE;
    desk_sys_kit_fill(site.playbook_hash, WORK_HASH_BYTES, DESK_LANDMARK_HASH_SEED);
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_LANDMARK_SET, &site, sizeof site)) return false;
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_PROBED, &probe, sizeof probe)) return false;
    return kit->has_pending_screen != 0u;
}

static bool landmark_load_local_checks(desk_sys_kit *kit) {
    work_screen_checks_loaded header = {0};
    work_screen_check record;
    unsigned char checks_pack[WORK_SCREEN_CHECKS_LOADED_BYTES + WORK_SCREEN_CHECK_BYTES];
    memset(&record, 0, sizeof record);
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, DESK_LANDMARK_HASH_SEED);
    header.record_count = 1u;
    record.step_index = 0u;
    record.kind = WORK_SCREEN_KIND_HASH;
    record.width = 1u;
    record.height = 1u;
    desk_sys_kit_fill(record.ref_hash, WORK_HASH_BYTES, 55u);
    memcpy(checks_pack, &header, sizeof header);
    memcpy(checks_pack + sizeof header, &record, sizeof record);
    return desk_sys_kit_step(kit, WORK_SCREEN_CHECKS_LOADED, checks_pack, sizeof checks_pack);
}

static bool landmark_setup_local_kit(desk_sys_kit *kit, unsigned char *pack) {
    if (!landmark_setup_kit(kit, pack)) return false;
    if (!landmark_load_local_checks(kit)) return false;
    return kit->has_pending_screen != 0u;
}

static void landmark_check_yes(desk_sys_kit *kit, ctest_t *test) {
    CHECK(test, kit->pending_screen_step == (uint32_t)GUEST_SCREEN_LANDMARK_STEP);
    CHECK(test, desk_sys_kit_answer_screen(kit, 55u));
    CHECK(test, kit->has_pending_verify != 0u);
    CHECK_EQ_U64(test, kit->pending_verify.question_code, WORK_QID_SESSION_ALIVE);
    CHECK_EQ_U64(test, kit->pending_verify.run_id, WORK_LANDMARK_RUN_ID);
    CHECK(test, desk_sys_kit_answer_landmark_verify(kit, WORK_VERIFY_YES));
    CHECK(test, console_lock_work_allowed(desk_sys_kit_console(kit)));
    CHECK_EQ_U64(test, console_lock_reason(desk_sys_kit_console(kit)), 0u);
}

static void t_landmark_local_hash_check_passes_without_outside_call(ctest_t *test) {
    framecheck_done done = {.request_num = 1u, .outcome = FRAMECHECK_MATCH};
    const verify_client_state *client;
    CHECK(test, landmark_setup_local_kit(&landmark_local_kit, landmark_pack));
    CHECK(test, desk_sys_kit_answer_screen(&landmark_local_kit, 55u));
    client = desk_sys_kit_verify_client(&landmark_local_kit);
    CHECK(test, client != NULL && client->pending.active != 0u);
    if (client == NULL) return;
    CHECK_EQ_U64(test, client->pending.question_kind, WORK_QKIND_LANDMARK);
    CHECK_EQ_U64(test, client->pending.step_index, WORK_LANDMARK_STEP_INDEX);
    CHECK_EQ_U64(test, client->pending.question_code, WORK_QID_SESSION_ALIVE);
    CHECK_EQ_U64(test, desk_sys_kit_verify_client(&landmark_local_kit)->items[0].used, 0u);
    CHECK(test, desk_sys_kit_step(&landmark_local_kit, WORK_FRAMECHECK_DONE, &done, sizeof done));
    CHECK(test, console_lock_work_allowed(desk_sys_kit_console(&landmark_local_kit)));
    CHECK_EQ_U64(test, console_lock_reason(desk_sys_kit_console(&landmark_local_kit)), 0u);
    CHECK_EQ_U64(test, verify_client_local_asked(desk_sys_kit_verify_client(&landmark_local_kit)), 0u);
}

static void t_console_session_yes_unlocks(ctest_t *test) {
    CHECK(test, landmark_setup_kit(&landmark_kit, landmark_pack));
    landmark_check_yes(&landmark_kit, test);
}

static void t_console_session_no_stops_signin(ctest_t *test) {
    CHECK(test, landmark_setup_kit(&landmark_kit, landmark_pack));
    CHECK(test, desk_sys_kit_answer_screen(&landmark_kit, 55u));
    CHECK(test, desk_sys_kit_answer_landmark_verify(&landmark_kit, WORK_VERIFY_NO));
    CHECK_EQ_U64(test, console_lock_reason(desk_sys_kit_console(&landmark_kit)), 8u);
    CHECK_EQ_U64(test, landmark_kit.counts.stop_req_count, 1u);
    CHECK(test, !console_lock_work_allowed(desk_sys_kit_console(&landmark_kit)));
}

static void t_run_verify_evidence_ignore_landmark_check_log(ctest_t *test) {
    CHECK(test, landmark_setup_kit(&landmark_kit, landmark_pack));
    CHECK(test, landmark_setup_kit(&landmark_control_kit, landmark_control_pack));
    landmark_check_yes(&landmark_kit, test);
    CHECK(test, desk_sys_kit_answer_landmark(&landmark_control_kit, GUEST_LANDMARK_PASSED));
    CHECK(test, console_lock_work_allowed(desk_sys_kit_console(&landmark_control_kit)));
    memcpy(&landmark_run_a, desk_sys_kit_run(&landmark_kit), sizeof landmark_run_a);
    memcpy(&landmark_run_b, desk_sys_kit_run(&landmark_control_kit), sizeof landmark_run_b);
    memcpy(&landmark_verify_a, desk_sys_kit_verify(&landmark_kit), sizeof landmark_verify_a);
    memcpy(&landmark_verify_b, desk_sys_kit_verify(&landmark_control_kit), sizeof landmark_verify_b);
    memcpy(&landmark_evidence_a, desk_sys_kit_evidence(&landmark_kit), sizeof landmark_evidence_a);
    memcpy(&landmark_evidence_b, desk_sys_kit_evidence(&landmark_control_kit), sizeof landmark_evidence_b);
    CHECK_EQ_MEM(test, &landmark_run_a, sizeof landmark_run_a, &landmark_run_b, sizeof landmark_run_b);
    CHECK_EQ_MEM(test, &landmark_verify_a, sizeof landmark_verify_a, &landmark_verify_b,
                 sizeof landmark_verify_b);
    CHECK_EQ_MEM(test, &landmark_evidence_a, sizeof landmark_evidence_a, &landmark_evidence_b,
                 sizeof landmark_evidence_b);
}

CTEST_SUITE("desk_landmark",
            {"landmark_local_hash_check_passes_without_outside_call",
             t_landmark_local_hash_check_passes_without_outside_call},
            {"console_session_yes_unlocks", t_console_session_yes_unlocks},
            {"console_session_no_stops_signin", t_console_session_no_stops_signin},
            {"run_verify_evidence_ignore_landmark_check_log",
             t_run_verify_evidence_ignore_landmark_check_log})
