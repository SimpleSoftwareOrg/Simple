#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit sites_kit;

static const char desk_sites_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char desk_sites_none_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"none\\\"}\"}]}}";

static const char desk_sites_job_a_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":31,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"alpha copy\\\",\\\"images\\\":[]}\"}]}}";

static const char desk_sites_job_b_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"2122232425262728292a2b2c2d2e2f30\\\","
    "\\\"pub_id\\\":\\\"3132333435363738393a3b3c3d3e3f40\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":32,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":2,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"bravo copy\\\",\\\"images\\\":[]}\"}]}}";

static bool desk_sites_setup(void) {
    work_step steps[3];
    desk_kit_reset(&sites_kit, 1800000000);
    if (!desk_kit_start(&sites_kit)) return false;
    if (!desk_kit_configure_desk(&sites_kit)) return false;
    desk_kit_bring_qmp_up(&sites_kit);
    sites_kit.auto_answer_landmark = 1u;
    sites_kit.auto_answer_verifier = 1u;
    memset(steps, 0, sizeof steps);
    steps[0].kind = WORK_STEP_MOVE;
    steps[0].cap_ticks = 30u;
    steps[0].pos_x = 400u;
    steps[0].pos_y = 300u;
    steps[1].kind = WORK_STEP_WAIT;
    steps[1].cap_ticks = 30u;
    steps[2].kind = WORK_STEP_KEY;
    steps[2].cap_ticks = 30u;
    steps[2].key_code = GUEST_KEY_TAB;
    if (!desk_kit_load_custom_playbook(&sites_kit, steps, 3u, 0u)) return false;
    return desk_kit_run_turns(&sites_kit, 1u, 0u);
}

static void desk_sites_queue_jobs(void) {
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_sites_ok_json};
    desk_kit_club_reply none_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_sites_none_json};
    desk_kit_queue_club(&sites_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, desk_sites_job_a_json});
    desk_kit_queue_club(&sites_kit, &ack_rep);
    desk_kit_queue_club(&sites_kit, &(desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, desk_sites_job_b_json});
    desk_kit_queue_club(&sites_kit, &ack_rep);
    desk_kit_queue_club(&sites_kit, &none_rep);
}

static bool desk_sites_drive_two_jobs(void) {
    for (uint32_t turn = 0u; turn < 400u; turn++) {
        uint32_t bytes = 0u;
        const club_calls_state *club;
        if (!desk_kit_run_turns(&sites_kit, 1u, 250u)) return false;
        club = desk_app_selector_state(&sites_kit.app, sites_kit.app.sel_club_calls, &bytes);
        if (club != NULL && club_calls_get_counters(club)->reports_acked >= 2u &&
            club_calls_get_counters(club)->claims_empty >= 1u) {
            return true;
        }
    }
    return false;
}

static bool desk_sites_inputs_only_site(uint16_t site_id) {
    uint32_t total = sites_kit.qmp_input_site_count;
    if (total == 0u) return false;
    for (uint32_t idx = 0u; idx < total; idx++) {
        if (sites_kit.qmp_input_sites[idx] != site_id) return false;
    }
    return true;
}

static bool desk_sites_inputs_in_order(uint16_t first_site, uint16_t second_site) {
    uint32_t first_count = 0u;
    uint32_t second_count = 0u;
    bool seen_second = false;
    for (uint32_t idx = 0u; idx < sites_kit.qmp_input_site_count; idx++) {
        uint16_t site_id = sites_kit.qmp_input_sites[idx];
        if (site_id == first_site) {
            if (seen_second) return false;
            first_count++;
        } else if (site_id == second_site) {
            seen_second = true;
            second_count++;
        } else {
            return false;
        }
    }
    return first_count > 0u && second_count > 0u;
}

static bool desk_sites_no_request_while_run_active(void) {
    for (uint32_t idx = 0u; idx < sites_kit.club_req_count; idx++) {
        if (sites_kit.club_reqs[idx].run_active != 0u) return false;
    }
    return sites_kit.club_req_count == 5u;
}

static bool desk_sites_push_rest(uint16_t site_id) {
    int64_t now_us = INT64_C(1800000000) * INT64_C(1000000);
    work_site_rested rested;
    memset(&rested, 0, sizeof rested);
    site_rest_site_key(site_id, rested.site_key);
    rested.requested_time_us = now_us;
    rested.rest_until_us = now_us + INT64_C(3600) * INT64_C(1000000);
    rested.person_id = 1u;
    if (desk_app_push_input(&sites_kit.app, WORK_SITE_RESTED, &rested, sizeof rested) != DESK_APP_OK) {
        return false;
    }
    return desk_kit_run_turns(&sites_kit, 1u, 0u);
}

static bool desk_sites_push_disabled(uint16_t site_id) {
    work_site_enabled_set changed;
    memset(&changed, 0, sizeof changed);
    site_rest_site_key(site_id, changed.site_key);
    changed.changed_time_us = INT64_C(1800000000) * INT64_C(1000000);
    changed.person_id = 1u;
    changed.enabled = 0u;
    if (desk_app_push_input(&sites_kit.app, WORK_SITE_ENABLED_SET, &changed, sizeof changed) != DESK_APP_OK) {
        return false;
    }
    return desk_kit_run_turns(&sites_kit, 1u, 0u);
}

static void desk_sites_check_refused_then_other_runs(ctest_t *test) {
    CHECK_EQ_U64(test, sites_kit.club_req_count, 5u);
    CHECK(test, desk_kit_req_has(&sites_kit, 0u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "\"action\":\"desk_report\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "\"lease_seq\":31"));
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "\"result\":\"stopped\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 2u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 3u, "\"lease_seq\":32"));
    CHECK(test, desk_kit_req_has(&sites_kit, 4u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_sites_inputs_only_site(2u));
}

static void t_desk_root_sites_two_sites_run_in_sequence(ctest_t *test) {
    CHECK(test, desk_sites_setup());
    desk_sites_queue_jobs();
    CHECK(test, desk_sites_drive_two_jobs());
    CHECK_EQ_U64(test, sites_kit.club_req_count, 5u);
    CHECK(test, desk_kit_req_has(&sites_kit, 0u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "\"lease_seq\":31"));
    CHECK(test, desk_kit_req_has(&sites_kit, 2u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has(&sites_kit, 3u, "\"lease_seq\":32"));
    CHECK(test, desk_kit_req_has(&sites_kit, 4u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_sites_no_request_while_run_active());
    CHECK(test, desk_sites_inputs_in_order(1u, 2u));
}

static void t_desk_root_sites_resting_job_does_not_block_other(ctest_t *test) {
    CHECK(test, desk_sites_setup());
    CHECK(test, desk_sites_push_rest(1u));
    desk_sites_queue_jobs();
    CHECK(test, desk_sites_drive_two_jobs());
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "site resting"));
    desk_sites_check_refused_then_other_runs(test);
}

static void t_desk_root_sites_disabled_job_does_not_block_other(ctest_t *test) {
    CHECK(test, desk_sites_setup());
    CHECK(test, desk_sites_push_disabled(1u));
    desk_sites_queue_jobs();
    CHECK(test, desk_sites_drive_two_jobs());
    CHECK(test, desk_kit_req_has(&sites_kit, 1u, "\"reason\":\"precond\""));
    desk_sites_check_refused_then_other_runs(test);
}

CTEST_SUITE("desk_root_sites",
            {"desk_root_sites_two_sites_run_in_sequence",
             t_desk_root_sites_two_sites_run_in_sequence},
            {"desk_root_sites_resting_job_does_not_block_other",
             t_desk_root_sites_resting_job_does_not_block_other},
            {"desk_root_sites_disabled_job_does_not_block_other",
             t_desk_root_sites_disabled_job_does_not_block_other})
