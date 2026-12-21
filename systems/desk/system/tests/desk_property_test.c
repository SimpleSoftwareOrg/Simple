#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    PROP_TRIALS = 48,
    PROP_EVENTS_PER_TRIAL = 40,
    PROP_STEP_COUNT = 4,
    PROP_GATE_STEP = 3,
    PROP_SITE_ID = 1,
    PROP_HASH_SITE = 17,
    PROP_HASH_CONTENT = 41
};

static desk_sys_kit prop_kit;
static _Alignas(8) unsigned char prop_pack_buf[4096];
static work_step prop_steps[PROP_STEP_COUNT];

static uint64_t prop_next_rng(uint64_t *state) {
    uint64_t value = *state + UINT64_C(0x9E3779B97F4A7C15);
    *state = value;
    value = (value ^ (value >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31u);
}

static bool prop_load_playbook(void) {
    work_playbook_loaded header = {0};
    uint32_t bytes;
    memset(prop_steps, 0, sizeof prop_steps);
    prop_steps[0].kind = WORK_STEP_TYPE;
    memcpy(prop_steps[0].text_ref, "title", 5u);
    prop_steps[0].cap_ticks = 8u;
    prop_steps[1].kind = WORK_STEP_UPLOAD;
    memcpy(prop_steps[1].text_ref, "image_1", 7u);
    prop_steps[1].cap_ticks = 8u;
    prop_steps[2].kind = WORK_STEP_WAIT;
    prop_steps[2].flags = WORK_STEP_FLAG_PREVIEW;
    prop_steps[2].cap_ticks = 8u;
    prop_steps[3].kind = WORK_STEP_CLICK;
    prop_steps[3].flags = WORK_STEP_FLAG_SUBMIT;
    prop_steps[3].pos_x = 920u;
    prop_steps[3].pos_y = 660u;
    prop_steps[3].cap_ticks = 8u;
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, PROP_HASH_SITE);
    header.wait_budget_ticks = 60u;
    header.step_cap = 16u;
    header.step_count = PROP_STEP_COUNT;
    header.gate_step = PROP_GATE_STEP;
    bytes = run_pack_playbook(&header, prop_steps, prop_pack_buf, sizeof prop_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&prop_kit, WORK_PLAYBOOK_LOADED, prop_pack_buf, bytes);
}

static bool prop_load_readback(void) {
    work_step step;
    work_readback_loaded header = {0};
    uint32_t bytes;
    memset(&step, 0, sizeof step);
    step.kind = WORK_STEP_WAIT;
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, PROP_HASH_SITE);
    header.max_tries = 2u;
    header.spacing_ticks = 2u;
    header.step_count = 1u;
    bytes = verify_pack_readback(&header, &step, prop_pack_buf, sizeof prop_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&prop_kit, WORK_READBACK_LOADED, prop_pack_buf, bytes);
}

static bool prop_setup_trial(uint64_t seed) {
    work_run_wanted wanted = {0};
    uint8_t flags = (uint8_t)(seed % 3u);
    if (!desk_sys_kit_open(&prop_kit)) return false;
    if (!desk_sys_kit_unlock_site(&prop_kit, PROP_SITE_ID, PROP_HASH_SITE)) return false;
    if (!desk_sys_kit_configure_guest(&prop_kit, 32u, 4u, 2u)) return false;
    if (!prop_load_playbook() || !prop_load_readback()) return false;
    desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, PROP_HASH_SITE);
    desk_sys_kit_fill(wanted.content_hash, WORK_HASH_BYTES, PROP_HASH_CONTENT);
    wanted.site_id = PROP_SITE_ID;
    wanted.flags = flags;
    return desk_sys_kit_step(&prop_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
}

static bool prop_do_input_or_screen(uint32_t roll) {
    if (roll == 0u && prop_kit.has_pending_input != 0u) {
        guest_input_sent sent = {.request_id = prop_kit.pending_input_id};
        prop_kit.has_pending_input = 0u;
        return desk_sys_kit_step(&prop_kit, GUEST_INPUT_SENT, &sent, sizeof sent);
    }
    if (roll == 1u && prop_kit.has_pending_input != 0u) {
        guest_input_failed fail = {.request_id = prop_kit.pending_input_id, .error_code = 2u};
        prop_kit.has_pending_input = 0u;
        return desk_sys_kit_step(&prop_kit, GUEST_INPUT_FAILED, &fail, sizeof fail);
    }
    if (roll == 2u && prop_kit.has_pending_screen != 0u) {
        return desk_sys_kit_answer_screen(&prop_kit, 55u);
    }
    if (roll == 3u && prop_kit.has_pending_screen != 0u) {
        guest_screen_failed fail = {.reason = 3u};
        prop_kit.has_pending_screen = 0u;
        return desk_sys_kit_step(&prop_kit, GUEST_SCREEN_FAILED, &fail, sizeof fail);
    }
    return true;
}

static bool prop_do_console_or_tick(uint32_t roll, uint32_t step_idx) {
    if (roll == 4u) {
        guest_console_probed probe = {.probe_time_us = prop_kit.time_us + step_idx,
                                      .status = (uint8_t)(1u + (step_idx % 3u))};
        return desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_PROBED, &probe, sizeof probe);
    }
    if (roll == 5u && prop_kit.has_pending_landmark != 0u) {
        return desk_sys_kit_answer_landmark(&prop_kit, (uint8_t)(step_idx & 1u));
    }
    if (roll == 6u) {
        guest_console_tick ctick = {.missed = step_idx % 3u};
        return desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_TICK, &ctick, sizeof ctick);
    }
    if (roll == 7u) {
        work_tick wtick = {.count = 1u};
        return desk_sys_kit_step(&prop_kit, WORK_TICK, &wtick, sizeof wtick);
    }
    return true;
}

static bool prop_send_preview_fields(void) {
    work_preview_fields header = {0};
    work_field_ref ref = {0};
    uint32_t bytes;
    desk_sys_kit_fill(header.frame_hash, WORK_HASH_BYTES, 55u);
    header.run_id = 1u;
    header.step_index = 2u;
    header.field_count = 1u;
    ref.field_code = WORK_FIELD_TITLE;
    if (!sha256_of("title", 5u, ref.field_hash)) return false;
    bytes = verify_pack_preview(&header, &ref, prop_pack_buf, sizeof prop_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&prop_kit, WORK_PREVIEW_FIELDS, prop_pack_buf, bytes);
}

static bool prop_do_verify_or_restart(uint32_t roll, uint32_t step_idx) {
    static const uint8_t codes[7] = {WORK_VERIFY_YES, WORK_VERIFY_NO, WORK_VERIFY_PRESENT,
                                     WORK_VERIFY_ABSENT, WORK_VERIFY_AMBIGUOUS, WORK_VERIFY_UNAVAILABLE,
                                     WORK_VERIFY_REFUSED};
    if (roll == 8u && prop_kit.has_pending_verify != 0u) {
        return desk_sys_kit_answer_verify(&prop_kit, codes[step_idx % 7u]);
    }
    if (roll == 9u && prop_kit.has_pending_preview != 0u) {
        return desk_sys_kit_answer_preview(&prop_kit, step_idx % 3u == 0u ? WORK_VERIFY_NO : WORK_VERIFY_YES);
    }
    if (roll == 10u && prop_kit.has_pending_readback != 0u) {
        return desk_sys_kit_answer_readback(&prop_kit, codes[step_idx % 7u]);
    }
    if (roll == 11u) return prop_send_preview_fields();
    if (roll == 12u) return desk_sys_kit_restart(&prop_kit, 2u + step_idx);
    return true;
}

static bool prop_lock_send_direct_input(uint32_t roll, uint32_t step_idx) {
    if (roll == 0u) {
        guest_input_click_wanted click = {.pos_x = 120u, .pos_y = 140u, .site_id = PROP_SITE_ID,
                                          .button = GUEST_BTN_LEFT,
                                          .flags = (step_idx & 1u) != 0u ? GUEST_INPUT_FLAG_SUBMIT : 0u};
        return desk_sys_kit_step(&prop_kit, GUEST_INPUT_CLICK_WANTED, &click, sizeof click);
    }
    if (roll == 1u) {
        guest_input_type_wanted typed = {.text_bytes = 5u};
        memcpy(prop_pack_buf, &typed, sizeof typed);
        memcpy(prop_pack_buf + sizeof typed, "title", 5u);
        return desk_sys_kit_step(&prop_kit, GUEST_INPUT_TYPE_WANTED, prop_pack_buf, (uint32_t)sizeof typed + 5u);
    }
    if (roll == 2u) {
        guest_input_key_wanted key_ev = {.key_code = GUEST_KEY_ENTER, .site_id = PROP_SITE_ID,
                                         .flags = (step_idx & 1u) != 0u ? GUEST_INPUT_FLAG_SUBMIT : 0u};
        return desk_sys_kit_step(&prop_kit, GUEST_INPUT_KEY_WANTED, &key_ev, sizeof key_ev);
    }
    return prop_do_input_or_screen(roll - 3u);
}

static bool prop_lock_send_console_event(uint32_t roll, uint32_t step_idx) {
    static const uint8_t probe_vals[5] = {GUEST_CONSOLE_PROBE_HELD, GUEST_CONSOLE_PROBE_FREE,
                                          GUEST_CONSOLE_PROBE_UNKNOWN, 0u, 99u};
    if (roll == 7u) {
        guest_screen_wanted wanted = {.step_num = step_idx};
        return desk_sys_kit_step(&prop_kit, GUEST_SCREEN_WANTED, &wanted, sizeof wanted);
    }
    if (roll == 8u) {
        guest_console_probed probe = {.probe_time_us = prop_kit.time_us + step_idx,
                                      .status = probe_vals[step_idx % 5u]};
        return desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_PROBED, &probe, sizeof probe);
    }
    if (roll == 9u) {
        guest_console_tick ctick = {.missed = step_idx % 4u};
        return desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_TICK, &ctick, sizeof ctick);
    }
    return true;
}

static bool prop_lock_send_landmark_or_work(uint32_t roll, uint32_t step_idx) {
    if (roll == 10u) {
        guest_console_landmark_checked checked = {.check_id = prop_kit.pending_landmark.check_id + (step_idx & 1u),
                                                  .site_id = PROP_SITE_ID,
                                                  .passed = (uint8_t)(step_idx % 3u)};
        return desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_LANDMARK_CHECKED, &checked, sizeof checked);
    }
    if (roll == 11u) {
        work_run_wanted wanted = {0};
        desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, (uint8_t)(step_idx + 1u));
        desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
        desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, PROP_HASH_SITE);
        desk_sys_kit_fill(wanted.content_hash, WORK_HASH_BYTES, PROP_HASH_CONTENT);
        wanted.site_id = PROP_SITE_ID;
        return desk_sys_kit_step(&prop_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
    }
    if (roll == 12u) {
        work_tick wtick = {.count = 1u};
        return desk_sys_kit_step(&prop_kit, WORK_TICK, &wtick, sizeof wtick);
    }
    if (roll == 13u) {
        work_site_cleared clear_ev = {.cleared_time_us = prop_kit.time_us + step_idx, .person_id = 7u};
        site_rest_site_key(PROP_SITE_ID, clear_ev.site_key);
        return desk_sys_kit_step(&prop_kit, WORK_SITE_CLEARED, &clear_ev, sizeof clear_ev);
    }
    return prop_do_verify_or_restart(roll == 14u ? 8u : 10u, step_idx);
}

static bool prop_setup_lock_trial(void) {
    guest_console_settings_set settings = {.probe_limit_ticks = 2u, .rest_ticks = 1u};
    guest_console_landmark_set site = {.landmark_code = 1u, .site_id = PROP_SITE_ID};
    if (!desk_sys_kit_open(&prop_kit)) return false;
    desk_sys_kit_fill(site.playbook_hash, EV_BLOB_HASH_BYTES, PROP_HASH_SITE);
    if (!desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_SETTINGS_SET, &settings, sizeof settings)) return false;
    if (!desk_sys_kit_step(&prop_kit, GUEST_CONSOLE_LANDMARK_SET, &site, sizeof site)) return false;
    if (!desk_sys_kit_configure_guest(&prop_kit, 32u, 4u, 2u)) return false;
    return prop_load_playbook() && prop_load_readback();
}

static void prop_check_lock_invariants(ctest_t *test) {
    CHECK_EQ_U64(test, prop_kit.counts.driver_while_locked, 0);
    CHECK_EQ_U64(test, prop_kit.counts.driver_after_lock, 0);
    CHECK_EQ_U64(test, prop_kit.counts.driver_without_landmark, 0);
    CHECK_EQ_U64(test, prop_kit.counts.captures_while_locked, 0);
    CHECK_EQ_U64(test, prop_kit.counts.captures_after_lock, 0);
    CHECK_EQ_U64(test, prop_kit.counts.captures_without_landmark, 0);
}

static void t_desk_property_submit_safety_over_interleavings(ctest_t *test) {
    uint64_t rng = UINT64_C(0xD15EA5E123456789);
    for (uint32_t trial = 0; trial < PROP_TRIALS; trial++) {
        CHECK(test, prop_setup_trial(prop_next_rng(&rng)));
        for (uint32_t step_idx = 0; step_idx < PROP_EVENTS_PER_TRIAL; step_idx++) {
            uint32_t roll = (uint32_t)(prop_next_rng(&rng) % 13u);
            if (roll <= 3u) CHECK(test, prop_do_input_or_screen(roll));
            else if (roll <= 7u) CHECK(test, prop_do_console_or_tick(roll, step_idx));
            else CHECK(test, prop_do_verify_or_restart(roll, step_idx));
            CHECK(test, prop_kit.counts.submit_max_per_run <= 1u);
            CHECK_EQ_U64(test, prop_kit.counts.submit_while_locked, 0);
            CHECK_EQ_U64(test, prop_kit.counts.submit_while_gate_closed, 0);
            prop_check_lock_invariants(test);
        }
    }
}

static bool prop_lock_dispatch(uint32_t roll, uint32_t step_idx) {
    if (roll <= 6u) return prop_lock_send_direct_input(roll, step_idx);
    if (roll <= 9u) return prop_lock_send_console_event(roll, step_idx);
    return prop_lock_send_landmark_or_work(roll, step_idx);
}

static void prop_lock_note_seen(uint32_t *saw_locked, uint32_t *saw_unlocked, uint32_t *saw_driver) {
    if (guest_gate_is_locked(desk_sys_kit_gate(&prop_kit))) *saw_locked = 1u;
    else *saw_unlocked = 1u;
    if (prop_kit.counts.driver_moves + prop_kit.counts.driver_buttons + prop_kit.counts.driver_keys > 0u) {
        *saw_driver = 1u;
    }
}

static void t_desk_property_lock_blocks_all_driver_entries_until_unlock_and_landmark(ctest_t *test) {
    uint64_t rng = UINT64_C(0xA5A5F00D515E0001);
    uint32_t saw_unlocked = 0u;
    uint32_t saw_locked = 0u;
    uint32_t saw_driver = 0u;
    for (uint32_t trial = 0; trial < PROP_TRIALS; trial++) {
        CHECK(test, prop_setup_lock_trial());
        for (uint32_t step_idx = 0; step_idx < PROP_EVENTS_PER_TRIAL; step_idx++) {
            uint32_t roll = (uint32_t)(prop_next_rng(&rng) % 16u);
            CHECK(test, prop_lock_dispatch(roll, step_idx));
            prop_lock_note_seen(&saw_locked, &saw_unlocked, &saw_driver);
            prop_check_lock_invariants(test);
        }
    }
    CHECK_EQ_U64(test, saw_locked, 1);
    CHECK_EQ_U64(test, saw_unlocked, 1);
    CHECK_EQ_U64(test, saw_driver, 1);
}

CTEST_SUITE("desk_property",
            {"desk_property_submit_safety_over_interleavings",
             t_desk_property_submit_safety_over_interleavings},
            {"desk_property_lock_blocks_driver_until_unlock",
             t_desk_property_lock_blocks_all_driver_entries_until_unlock_and_landmark})
