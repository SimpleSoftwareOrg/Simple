#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

enum { WAIT_TURNS_MOST = 400, WAIT_NEW_HASH_SEED = 90 };

static desk_root_kit wait_kit;

static const char wait_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake approved venue copy\\\",\\\"images\\\":[]}\"}]}}";

static const run_state *wait_run(void) {
    return desk_app_selector_state(&wait_kit.app, wait_kit.app.sel_run, NULL);
}

static bool wait_turns_until(bool active) {
    for (uint32_t turn = 0u; turn < WAIT_TURNS_MOST; turn++) {
        if (run_is_active(wait_run()) == active) return true;
        simclock_advance(&wait_kit.clock, 500u);
        desk_kit_answer_pending(&wait_kit);
        if (desk_root_turn_ctl(&wait_kit.app, &wait_kit.ctl) != DESK_APP_OK) return false;
    }
    return false;
}

static bool wait_open_with_a_run(void) {
    desk_kit_club_reply job = {HTTPS_ANSWERED, 200u, 1u, 0u, wait_job_json};
    desk_kit_reset(&wait_kit, 1800000000);
    if (!desk_kit_start(&wait_kit) || !desk_kit_configure_desk(&wait_kit)) return false;
    desk_kit_bring_qmp_up(&wait_kit);
    wait_kit.auto_answer_landmark = 1u;
    if (!desk_kit_run_turns(&wait_kit, 6u, 100u)) return false;
    desk_kit_queue_club(&wait_kit, &job);
    return wait_turns_until(true);
}

static void wait_set_new_playbook(void) {
    const run_state *run = wait_run();
    desk_ctl_parsed *cfg = &wait_kit.ctl.active_settings;
    desk_kit_fill_bytes(cfg->playbook_hdr.playbook_hash, WORK_HASH_BYTES, WAIT_NEW_HASH_SEED);
    cfg->playbook_hdr.wait_budget_ticks = run->wait_budget_ticks;
    cfg->playbook_hdr.step_cap = run->step_cap;
    cfg->playbook_hdr.step_count = run->step_count;
    cfg->playbook_hdr.gate_step = run->gate_step;
    memcpy(cfg->playbook_steps, run->steps, (size_t)run->step_count * sizeof(work_step));
    cfg->has_playbook = 1u;
    wait_kit.ctl.settings_loaded = 1u;
    wait_kit.ctl.settings_dirty_apply = 1u;
}

static bool wait_has_new_playbook(void) {
    return memcmp(wait_run()->playbook_hash, wait_kit.ctl.active_settings.playbook_hdr.playbook_hash, WORK_HASH_BYTES) == 0;
}

static void t_a_playbook_set_during_a_run_comes_after_it(ctest_t *test) {
    CHECK(test, wait_open_with_a_run());
    wait_set_new_playbook();
    CHECK_EQ_I64(test, desk_root_turn_ctl(&wait_kit.app, &wait_kit.ctl), DESK_APP_OK);
    CHECK(test, run_is_active(wait_run()) && !wait_has_new_playbook());
    CHECK(test, wait_turns_until(false));
    CHECK(test, !wait_has_new_playbook());
    for (uint32_t turn = 0u; turn < 4u; turn++) CHECK_EQ_I64(test, desk_root_turn_ctl(&wait_kit.app, &wait_kit.ctl), DESK_APP_OK);
    CHECK(test, wait_has_new_playbook());
    CHECK_EQ_U64(test, wait_kit.ctl.settings_dirty_apply, 0u);
}

CTEST_SUITE("desk_root_settings_wait", {"a_playbook_set_during_a_run_comes_after_it", t_a_playbook_set_during_a_run_comes_after_it})
