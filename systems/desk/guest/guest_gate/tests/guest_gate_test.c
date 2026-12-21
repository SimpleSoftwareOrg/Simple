#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

enum {
    GATE_TEST_AREA = 16384,
    GATE_TEST_JOURNAL = 65536,
    GATE_TEST_STEP = 4096
};

static _Alignas(8) unsigned char gate_test_area[GATE_TEST_AREA];
static _Alignas(8) unsigned char gate_test_journal[GATE_TEST_JOURNAL];
static guest_gate_state gate_test_state;
static const guest_gate_state gate_test_initial = {.locked = 1u, .reserved = {0}};
static evtest_kit gate_test_kit;
static const int64_t gate_test_time = INT64_C(1700000000000000);

static const ev_instance gate_test_instances[] = {
    {.module = &guest_gate_module, .state = &gate_test_state, .initial = &gate_test_initial,
     .state_bytes = sizeof gate_test_state},
};

static const ev_subsystem gate_test_subsystem = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = gate_test_instances,
    .instance_count = 1,
};

static const ev_kind_ref gate_test_inputs[] = {
    {GUEST_INPUT_POINTER_MOVE, &guest_input_pointer_move_entry},
    {GUEST_INPUT_BUTTON, &guest_input_button_entry},
    {GUEST_INPUT_KEY, &guest_input_key_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {GUEST_INPUT_FAILED, &guest_input_failed_entry},
    {GUEST_INPUT_RUN_STARTED, &guest_input_run_started_entry},
};

static bool gate_test_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &gate_test_subsystem,
                            .module = "guest.guest_gate", .area = gate_test_area,
                            .area_bytes = sizeof gate_test_area, .system_number = 1};
    evtest_kit_config extra = {.journal = gate_test_journal, .journal_bytes = sizeof gate_test_journal,
                               .step_bytes = GATE_TEST_STEP, .inputs = gate_test_inputs,
                               .input_count = sizeof gate_test_inputs / sizeof gate_test_inputs[0]};
    return evtest_kit_open(&gate_test_kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc gate_test_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = gate_test_time, .stored = true};
    return evtest_kit_step(&gate_test_kit, &event);
}

static void t_guest_gate_starts_locked_and_blocks_all_three(ctest_t *test) {
    guest_input_pointer_move move = {.request_id = 11, .pos_x = 10, .pos_y = 20, .delay_us = 5000};
    guest_input_button button = {.request_id = 12, .delay_us = 30000, .button = 1, .pressed = 1};
    guest_input_key key_ev = {.request_id = 13, .delay_us = 25000, .key_code = 1, .pressed = 1};
    guest_input_failed failed;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, gate_test_open());
    CHECK(test, guest_gate_is_locked(&gate_test_state));
    CHECK(test, guest_gate_is_locked(NULL));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_POINTER_MOVE, &move, sizeof move), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_INPUT_FAILED);
    memcpy(&failed, payload, sizeof failed);
    CHECK_EQ_U64(test, failed.request_id, 11);
    CHECK_EQ_U64(test, failed.error_code, 1);
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_BUTTON, &button, sizeof button), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_INPUT_FAILED);
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_KEY, &key_ev, sizeof key_ev), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_INPUT_FAILED);
}

static void t_guest_gate_forwards_after_unlock_and_relocks(ctest_t *test) {
    guest_console_unlocked unlocked = {{0}};
    guest_console_locked locked = {{0}};
    guest_input_pointer_move move = {.request_id = 21, .pos_x = 100, .pos_y = 200, .delay_us = 5000};
    guest_input_button button = {.request_id = 22, .delay_us = 30000, .button = 1, .pressed = 1};
    guest_input_key key_ev = {.request_id = 23, .delay_us = 25000, .key_code = 49, .pressed = 1};
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, gate_test_open());
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked), EVTEST_OK);
    CHECK(test, !guest_gate_is_locked(&gate_test_state));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_POINTER_MOVE, &move, sizeof move), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_DRIVER_POINTER_MOVE);
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_BUTTON, &button, sizeof button), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_DRIVER_BUTTON);
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_KEY, &key_ev, sizeof key_ev), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_DRIVER_KEY);
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_LOCKED, &locked, sizeof locked), EVTEST_OK);
    CHECK(test, guest_gate_is_locked(&gate_test_state));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_BUTTON, &button, sizeof button), EVTEST_OK);
    CHECK(test, evtest_output(&gate_test_kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_INPUT_FAILED);
}

static bool gate_test_key_out(uint16_t key_code, uint8_t pressed, uint16_t want_kind, uint32_t want_err) {
    guest_input_key key_ev = {.request_id = 55, .delay_us = 25000, .key_code = key_code, .pressed = pressed};
    ev_head head;
    const unsigned char *payload = NULL;
    if (gate_test_step(GUEST_INPUT_KEY, &key_ev, sizeof key_ev) != EVTEST_OK) return false;
    if (!evtest_output(&gate_test_kit.bench, 0, &head, &payload) || head.kind != want_kind) return false;
    if (want_kind == GUEST_INPUT_FAILED) {
        guest_input_failed failed;
        memcpy(&failed, payload, sizeof failed);
        return failed.error_code == want_err;
    }
    return true;
}

static void t_guest_gate_allows_shift_tab_tracks_mods(ctest_t *test) {
    guest_console_unlocked unlocked = {{0}};
    CHECK(test, gate_test_open());
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked), EVTEST_OK);
    CHECK(test, gate_test_key_out(70u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 1u);
    CHECK(test, gate_test_key_out(50u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK(test, gate_test_key_out(49u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 1u);
    CHECK(test, gate_test_key_out(50u, 0u, GUEST_DRIVER_KEY, 0u));
    CHECK(test, gate_test_key_out(70u, 0u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 0u);
    CHECK_EQ_U64(test, guest_gate_held_mods(NULL), 0u);
}

static void t_guest_gate_refuses_bad_chords_and_clears_mods(ctest_t *test) {
    guest_console_unlocked unlocked = {{0}};
    guest_input_failed drv_fail = {.request_id = 1, .error_code = 9};
    guest_input_run_started start = {.run_id = 2, .site_id = 1};
    CHECK(test, gate_test_open());
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked), EVTEST_OK);
    CHECK(test, gate_test_key_out(71u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(72u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(73u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(69u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(70u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_FAILED, &drv_fail, sizeof drv_fail), EVTEST_OK);
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 0u);
    CHECK(test, gate_test_key_out(70u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_RUN_STARTED, &start, sizeof start), EVTEST_OK);
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 0u);
}

CTEST_SUITE("guest_gate",
            {"guest_gate_starts_locked_and_blocks_all_three", t_guest_gate_starts_locked_and_blocks_all_three},
            {"guest_gate_forwards_after_unlock_and_relocks", t_guest_gate_forwards_after_unlock_and_relocks},
            {"guest_gate_allows_shift_tab_tracks_mods", t_guest_gate_allows_shift_tab_tracks_mods},
            {"guest_gate_refuses_bad_chords_and_clears_mods",
             t_guest_gate_refuses_bad_chords_and_clears_mods})
