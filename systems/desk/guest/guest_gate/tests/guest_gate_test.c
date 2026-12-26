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
    {GUEST_INPUT_KEY_WANTED, &guest_input_key_wanted_entry},
    {GUEST_INPUT_REFUSED, &guest_input_refused_entry},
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
    guest_input_key key_ev = {.request_id = 23, .delay_us = 25000, .key_code = 48, .pressed = 1};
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
    CHECK(test, gate_test_key_out(48u, 1u, GUEST_INPUT_FAILED, 2u));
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
    CHECK(test, gate_test_key_out(71u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK(test, gate_test_key_out(71u, 0u, GUEST_DRIVER_KEY, 0u));
    CHECK(test, gate_test_key_out(73u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(73u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(69u, 1u, GUEST_INPUT_FAILED, 2u));
    CHECK(test, gate_test_key_out(70u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_FAILED, &drv_fail, sizeof drv_fail), EVTEST_OK);
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 0u);
    CHECK(test, gate_test_key_out(70u, 1u, GUEST_DRIVER_KEY, 0u));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_RUN_STARTED, &start, sizeof start), EVTEST_OK);
    CHECK_EQ_U64(test, guest_gate_held_mods(&gate_test_state), 0u);
}

static bool gate_test_start(void) {
    guest_console_unlocked unlocked = {{0}};
    return gate_test_open() && gate_test_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked) == EVTEST_OK;
}

static bool gate_test_press(uint16_t key_code) {
    return gate_test_key_out(key_code, 1u, GUEST_DRIVER_KEY, 0u);
}

static bool gate_test_refused(uint16_t key_code) {
    return gate_test_key_out(key_code, 1u, GUEST_INPUT_FAILED, 2u);
}

static bool gate_test_release(uint16_t key_code) {
    return gate_test_key_out(key_code, 0u, GUEST_DRIVER_KEY, 0u);
}

static void t_right_alt_reaches_the_keys_of_the_layout(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_press(GUEST_KEY_A));
    CHECK(test, gate_test_press(GUEST_KEY_4));
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_press(GUEST_KEY_SLASH));
    CHECK(test, gate_test_release(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_release(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_press(GUEST_KEY_SPACE));
}

static void t_right_alt_refuses_every_other_key(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
    CHECK(test, gate_test_refused(GUEST_KEY_TAB));
    CHECK(test, gate_test_refused(GUEST_KEY_ENTER));
    CHECK(test, gate_test_refused(GUEST_KEY_SPACE));
    CHECK(test, gate_test_refused(GUEST_KEY_1));
}

static void t_right_alt_refuses_every_other_modifier(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_refused(GUEST_KEY_CTRL));
    CHECK(test, gate_test_refused(GUEST_KEY_ALT));
    CHECK(test, gate_test_refused(GUEST_KEY_SUPER));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
}

static void t_ctrl_alone_opens_nothing(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_CTRL));
    CHECK(test, gate_test_refused(GUEST_KEY_U));
    CHECK(test, gate_test_refused(GUEST_KEY_L));
    CHECK(test, gate_test_refused(GUEST_KEY_W));
    CHECK(test, gate_test_refused(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_refused(GUEST_KEY_ALT));
}

static void t_ctrl_shift_opens_only_u(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_CTRL));
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_refused(GUEST_KEY_I));
    CHECK(test, gate_test_refused(GUEST_KEY_TAB));
    CHECK(test, gate_test_refused(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_refused(GUEST_KEY_L));
}

static void t_a_number_begins_with_ctrl_shift_u(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_CTRL));
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_press(GUEST_KEY_U));
    CHECK(test, gate_test_release(GUEST_KEY_U));
    CHECK(test, gate_test_release(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_refused(GUEST_KEY_U));
    CHECK(test, gate_test_release(GUEST_KEY_CTRL));
    CHECK(test, gate_test_press(GUEST_KEY_L));
}

static void t_no_other_order_opens_a_shortcut(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_refused(GUEST_KEY_CTRL));
    CHECK(test, gate_test_release(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
}

static void t_neither_alt_key_opens_a_shortcut(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_ALT));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
    CHECK(test, gate_test_release(GUEST_KEY_ALT));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK(test, gate_test_refused(GUEST_KEY_F4));
}

static void t_a_lock_a_failure_and_a_new_run_forget_what_was_held(ctest_t *test) {
    guest_console_unlocked unlocked = {{0}};
    guest_console_locked locked = {{0}};
    guest_input_failed drv_fail = {.request_id = 1, .error_code = 9};
    guest_input_run_started start = {.run_id = 2, .site_id = 1};
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_LOCKED, &locked, sizeof locked), EVTEST_OK);
    CHECK_EQ_I64(test, gate_test_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked), EVTEST_OK);
    CHECK(test, gate_test_press(GUEST_KEY_SPACE));
    CHECK(test, gate_test_press(GUEST_KEY_ALT_RIGHT));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_FAILED, &drv_fail, sizeof drv_fail), EVTEST_OK);
    CHECK(test, gate_test_press(GUEST_KEY_SPACE));
    CHECK(test, gate_test_press(GUEST_KEY_CTRL));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_RUN_STARTED, &start, sizeof start), EVTEST_OK);
    CHECK(test, gate_test_press(GUEST_KEY_SPACE));
}

static uint32_t gate_test_passing(uint16_t *last) {
    uint32_t passing = 0u;
    for (uint16_t key = GUEST_KEY_A; key <= GUEST_KEY_MAX; key++) {
        if (gate_test_refused(key)) continue;
        *last = key;
        passing++;
        if (!gate_test_release(key)) return 0u;
    }
    return passing;
}

static void t_alt_opens_only_the_start_page(ctest_t *test) {
    uint16_t last = 0u;
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_refused(GUEST_KEY_HOME));
    CHECK(test, gate_test_press(GUEST_KEY_ALT));
    CHECK_EQ_U64(test, gate_test_passing(&last), 1u);
    CHECK_EQ_U64(test, last, GUEST_KEY_HOME);
    CHECK(test, gate_test_release(GUEST_KEY_ALT));
    CHECK(test, gate_test_refused(GUEST_KEY_HOME));
}

static void t_alt_waits_until_nothing_is_held(ctest_t *test) {
    static const uint16_t others[] = {GUEST_KEY_SHIFT, GUEST_KEY_CTRL, GUEST_KEY_ALT_RIGHT};
    CHECK(test, gate_test_start());
    for (uint32_t index = 0u; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, gate_test_press(others[index]));
        CHECK(test, gate_test_refused(GUEST_KEY_ALT));
        CHECK(test, gate_test_refused(GUEST_KEY_HOME));
        CHECK(test, gate_test_release(others[index]));
    }
}

static guest_gate_number gate_test_number(uint32_t code) {
    return (guest_gate_number){.phase = (uint8_t)(code / 8u),
                               .stopped = (uint8_t)(code & 1u),
                               .person = (uint8_t)((code >> 1u) & 1u),
                               .unsure = (uint8_t)((code >> 2u) & 1u)};
}

static void t_the_closing_escape_is_allowed_from_one_state_only(ctest_t *test) {
    uint32_t allowed = 0u;
    for (uint32_t code = 0u; code < (GUEST_NUMBER_LEFT + 1u) * 8u; code++) {
        guest_gate_number number = gate_test_number(code);
        if (!guest_gate_closing_escape_allowed(&number)) continue;
        allowed++;
        CHECK_EQ_U64(test, number.phase, GUEST_NUMBER_OPEN);
        CHECK(test, number.stopped == 1u && number.person == 0u && number.unsure == 0u);
    }
    CHECK_EQ_U64(test, allowed, 1u);
    CHECK(test, !guest_gate_closing_escape_allowed(NULL));
}

static guest_gate_number gate_test_open_number(ctest_t *test) {
    guest_gate_number number = {0};
    guest_gate_number_pressed(&number, GUEST_NUMBER_KEY_BEGINS);
    CHECK_EQ_U64(test, number.phase, GUEST_NUMBER_BEGINNING);
    guest_gate_number_done(&number, GUEST_NUMBER_KEY_BEGINS);
    CHECK_EQ_U64(test, number.phase, GUEST_NUMBER_OPEN);
    number.stopped = 1u;
    return number;
}

static void t_a_number_is_closed_only_when_the_monitor_said_so(ctest_t *test) {
    guest_gate_number number = gate_test_open_number(test);
    guest_gate_number_pressed(&number, GUEST_NUMBER_KEY_CLOSES);
    CHECK(test, !guest_gate_closing_escape_allowed(&number) && guest_gate_number_half_typed(&number));
    guest_gate_number_refused(&number, GUEST_NUMBER_KEY_CLOSES);
    CHECK(test, guest_gate_closing_escape_allowed(&number));
    guest_gate_number_pressed(&number, GUEST_NUMBER_KEY_CLOSES);
    guest_gate_number_done(&number, GUEST_NUMBER_KEY_CLOSES);
    CHECK(test, !guest_gate_closing_escape_allowed(&number) && !guest_gate_number_half_typed(&number));
}

static void t_no_escape_after_an_answer_that_was_lost(ctest_t *test) {
    guest_gate_number number = gate_test_open_number(test);
    guest_gate_number_unknown(&number);
    CHECK(test, !guest_gate_closing_escape_allowed(&number) && guest_gate_number_half_typed(&number));
}

static void t_a_refused_escape_is_not_tried_again(ctest_t *test) {
    guest_gate_number number = gate_test_open_number(test);
    guest_gate_number_pressed(&number, GUEST_NUMBER_KEY_ESCAPE);
    CHECK(test, !guest_gate_closing_escape_allowed(&number) && !guest_gate_number_half_typed(&number));
    guest_gate_number_refused(&number, GUEST_NUMBER_KEY_ESCAPE);
    CHECK(test, !guest_gate_closing_escape_allowed(&number) && guest_gate_number_half_typed(&number));
}

static bool gate_test_ask_key(uint16_t key_code) {
    guest_input_key_wanted wanted = {.key_code = key_code};
    return gate_test_step(GUEST_INPUT_KEY_WANTED, &wanted, sizeof wanted) == EVTEST_OK;
}

static void t_a_plain_enter_passes_only_when_it_was_asked_as_a_key(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_refused(GUEST_KEY_ENTER));
    CHECK(test, gate_test_ask_key(GUEST_KEY_ENTER));
    CHECK(test, gate_test_press(GUEST_KEY_ENTER));
    CHECK(test, gate_test_release(GUEST_KEY_ENTER));
    CHECK(test, gate_test_refused(GUEST_KEY_ENTER));
    CHECK(test, gate_test_ask_key(GUEST_KEY_TAB));
    CHECK(test, gate_test_refused(GUEST_KEY_ENTER));
}

static void t_a_refused_request_leaves_no_plain_enter_behind(ctest_t *test) {
    guest_input_refused refused = {0};
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_ask_key(GUEST_KEY_ENTER));
    CHECK_EQ_I64(test, gate_test_step(GUEST_INPUT_REFUSED, &refused, sizeof refused), EVTEST_OK);
    CHECK(test, gate_test_refused(GUEST_KEY_ENTER));
}

static void t_shift_enter_passes_as_a_line_break(ctest_t *test) {
    CHECK(test, gate_test_start());
    CHECK(test, gate_test_press(GUEST_KEY_SHIFT));
    CHECK(test, gate_test_press(GUEST_KEY_ENTER));
}

CTEST_SUITE("guest_gate",
            {"alt_opens_only_the_start_page", t_alt_opens_only_the_start_page},
            {"alt_waits_until_nothing_is_held", t_alt_waits_until_nothing_is_held},
            {"a_plain_enter_passes_only_when_it_was_asked_as_a_key", t_a_plain_enter_passes_only_when_it_was_asked_as_a_key},
            {"a_refused_request_leaves_no_plain_enter_behind", t_a_refused_request_leaves_no_plain_enter_behind},
            {"shift_enter_passes_as_a_line_break", t_shift_enter_passes_as_a_line_break},
            {"the_closing_escape_is_allowed_from_one_state_only", t_the_closing_escape_is_allowed_from_one_state_only},
            {"a_number_is_closed_only_when_the_monitor_said_so", t_a_number_is_closed_only_when_the_monitor_said_so},
            {"a_refused_escape_is_not_tried_again", t_a_refused_escape_is_not_tried_again},
            {"right_alt_reaches_the_keys_of_the_layout", t_right_alt_reaches_the_keys_of_the_layout},
            {"right_alt_refuses_every_other_key", t_right_alt_refuses_every_other_key},
            {"right_alt_refuses_every_other_modifier", t_right_alt_refuses_every_other_modifier},
            {"ctrl_alone_opens_nothing", t_ctrl_alone_opens_nothing},
            {"no_escape_after_an_answer_that_was_lost", t_no_escape_after_an_answer_that_was_lost},
            {"ctrl_shift_opens_only_u", t_ctrl_shift_opens_only_u},
            {"a_number_begins_with_ctrl_shift_u", t_a_number_begins_with_ctrl_shift_u},
            {"no_other_order_opens_a_shortcut", t_no_other_order_opens_a_shortcut},
            {"neither_alt_key_opens_a_shortcut", t_neither_alt_key_opens_a_shortcut},
            {"a_lock_a_failure_and_a_new_run_forget_what_was_held",
             t_a_lock_a_failure_and_a_new_run_forget_what_was_held},
            {"guest_gate_starts_locked_and_blocks_all_three", t_guest_gate_starts_locked_and_blocks_all_three},
            {"guest_gate_forwards_after_unlock_and_relocks", t_guest_gate_forwards_after_unlock_and_relocks},
            {"guest_gate_allows_shift_tab_tracks_mods", t_guest_gate_allows_shift_tab_tracks_mods},
            {"guest_gate_refuses_bad_chords_and_clears_mods",
             t_guest_gate_refuses_bad_chords_and_clears_mods})
