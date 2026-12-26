#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit keys_kit;

static bool desk_keys_setup_unlocked_qmp(void) {
    desk_kit_reset(&keys_kit, 1800000000);
    if (!desk_kit_start(&keys_kit)) return false;
    if (!desk_kit_configure_desk(&keys_kit)) return false;
    desk_kit_bring_qmp_up(&keys_kit);
    keys_kit.auto_answer_landmark = 1u;
    if (!desk_kit_run_turns(&keys_kit, 6u, 100u)) return false;
    return !desk_app_host_locked(&keys_kit.app);
}

static bool desk_keys_send(uint16_t key_code, uint8_t pressed, uint64_t request_id) {
    desk_app_mon_req req = {.kind = DESK_MON_KEY, .button_or_pressed = pressed, .key_or_pad = key_code,
                            .request_id = request_id};
    return desk_app_enqueue_mon(&keys_kit.app, &req) && desk_kit_run_turns(&keys_kit, 3u, 50u);
}

static const char keys_esc_down[] = "{\"type\":\"qcode\",\"data\":\"esc\"},\"down\":true";

static bool desk_keys_half_type(void) {
    static const uint16_t chord[3] = {GUEST_KEY_CTRL, GUEST_KEY_SHIFT, GUEST_KEY_U};
    static const uint16_t digits[2] = {GUEST_KEY_4, GUEST_KEY_5};
    for (uint32_t index = 0u; index < 3u; index++) {
        if (!desk_keys_send(chord[index], 1u, 50u + index)) return false;
    }
    for (uint32_t index = 3u; index > 0u; index--) {
        if (!desk_keys_send(chord[index - 1u], 0u, 60u + index)) return false;
    }
    for (uint32_t index = 0u; index < 2u; index++) {
        if (!desk_keys_send(digits[index], 1u, 70u + index)) return false;
        if (!desk_keys_send(digits[index], 0u, 80u + index)) return false;
    }
    return keys_kit.app.mon_number.phase == GUEST_NUMBER_OPEN;
}

static void t_desk_keys_a_stop_inside_a_number_sends_one_escape(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_half_type());
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 0u);
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 50u));
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 1u);
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
    CHECK(test, !desk_app_half_typed(&keys_kit.app));
}

static void t_desk_keys_no_escape_after_a_whole_number(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_half_type());
    CHECK(test, desk_keys_send(GUEST_KEY_SPACE, 1u, 90u));
    CHECK(test, desk_keys_send(GUEST_KEY_SPACE, 0u, 91u));
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 0u);
    CHECK(test, !desk_app_half_typed(&keys_kit.app));
}

static void t_desk_keys_nothing_is_pressed_when_the_focus_is_elsewhere(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    keys_kit.app.mon_focus = DESK_FOCUS_ELSEWHERE;
    CHECK(test, desk_keys_send(GUEST_KEY_W, 1u, 90u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "input-send-event"), 0u);
}

static void t_desk_keys_a_number_is_not_begun_when_the_focus_moved(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_send(GUEST_KEY_W, 1u, 90u));
    CHECK(test, desk_keys_send(GUEST_KEY_W, 0u, 91u));
    keys_kit.app.mon_focus = DESK_FOCUS_ELSEWHERE;
    CHECK(test, desk_keys_send(GUEST_KEY_CTRL, 1u, 92u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"ctrl\""), 0u);
}

static bool desk_keys_type_a_space(uint32_t silent, uint32_t wrong) {
    if (!desk_keys_setup_unlocked_qmp()) return false;
    keys_kit.word_silent = silent;
    keys_kit.word_no = wrong;
    return desk_keys_send(GUEST_KEY_W, 1u, 90u) && desk_keys_send(GUEST_KEY_W, 0u, 91u) &&
           desk_keys_send(GUEST_KEY_SPACE, 1u, 92u);
}

static void t_desk_keys_a_space_waits_until_the_word_is_shown(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(1u, 0u));
    uint32_t number = desk_app_word_waiting(&keys_kit.app);
    CHECK(test, number != 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 0u);
    CHECK(test, !desk_app_word_answer(&keys_kit.app, number + 1u, true));
    CHECK(test, desk_app_word_answer(&keys_kit.app, number, true));
    CHECK(test, desk_kit_run_turns(&keys_kit, 3u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 1u);
}

static void t_desk_keys_a_space_is_never_pressed_without_an_answer(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(1u, 0u));
    uint32_t number = desk_app_word_waiting(&keys_kit.app);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 500u));
    CHECK_EQ_U64(test, desk_app_word_waiting(&keys_kit.app), 0u);
    CHECK(test, !desk_app_word_answer(&keys_kit.app, number, true));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 0u);
}

static void t_desk_keys_a_late_answer_is_not_taken(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(1u, 0u));
    uint32_t number = desk_app_word_waiting(&keys_kit.app);
    simclock_advance(&keys_kit.clock, DESK_APP_WORD_WAIT_US / 1000u + 1u);
    CHECK(test, !desk_app_word_answer(&keys_kit.app, number, true));
    CHECK(test, desk_kit_run_turns(&keys_kit, 3u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 0u);
}

static void t_desk_keys_half_a_word_or_a_wrong_field_stops(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(0u, 1u));
    CHECK(test, desk_kit_run_turns(&keys_kit, 6u, 50u));
    CHECK_EQ_U64(test, desk_app_word_waiting(&keys_kit.app), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 0u);
}

static void t_desk_keys_no_escape_after_a_person_arrived(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_half_type());
    keys_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 4u, 1000u));
    keys_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 10u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 0u);
    CHECK(test, desk_app_half_typed(&keys_kit.app));
}

static void t_desk_keys_no_escape_when_the_monitor_went_down(ctest_t *test) {
    guestmon_down down = {.reason = 1u};
    unsigned char down_raw[sizeof down];
    evhost_delivery down_in = {.system = 0u, .again = false,
                               .head = {.kind = GUEST_GUESTMON_DOWN, .len = sizeof down}};
    memcpy(down_raw, &down, sizeof down);
    down_in.payload = down_raw;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_half_type());
    CHECK(test, desk_app_handle_driver(&keys_kit.app, &down_in));
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 0u);
    CHECK(test, desk_app_half_typed(&keys_kit.app));
}

static void t_desk_keys_a_failed_head_forgets_its_word(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(1u, 0u));
    CHECK(test, desk_app_word_waiting(&keys_kit.app) != 0u);
    desk_app_fail_head(&keys_kit.app, DESK_APP_ERR_STUCK_KEY);
    CHECK_EQ_U64(test, desk_app_word_waiting(&keys_kit.app), 0u);
}

static void t_desk_keys_the_wait_for_a_word_ignores_the_wall_clock(ctest_t *test) {
    CHECK(test, desk_keys_type_a_space(1u, 0u));
    simclock_wall_set(&keys_kit.clock, 1700000000, 0u);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 500u));
    CHECK_EQ_U64(test, desk_app_word_waiting(&keys_kit.app), 0u);
}

static bool desk_keys_lose_the_answer(uint16_t key_code, uint32_t reason) {
    desk_app_mon_req req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = key_code, .request_id = 95u};
    guestmon_failed failed = {.reason = (uint8_t)reason};
    unsigned char raw[sizeof failed];
    evhost_delivery answer = {.system = 0u, .again = false, .head = {.kind = GUEST_GUESTMON_FAILED, .len = sizeof failed}};
    memcpy(raw, &failed, sizeof failed);
    answer.payload = raw;
    if (!desk_app_enqueue_mon(&keys_kit.app, &req)) return false;
    desk_app_step_drivers(&keys_kit.app, 0u, false);
    if (desk_app_word_answer(&keys_kit.app, desk_app_word_waiting(&keys_kit.app), true)) {
        desk_app_step_drivers(&keys_kit.app, 0u, false);
    }
    if (keys_kit.app.mon_active_kind != DESK_MON_KEY) return false;
    return desk_app_handle_driver(&keys_kit.app, &answer) && desk_kit_run_turns(&keys_kit, 12u, 50u);
}

static void t_desk_keys_a_lost_closing_key_leaves_the_number_half_typed(ctest_t *test) {
    static const uint32_t lost[] = {GUESTMON_FAIL_TIMEOUT, GUESTMON_FAIL_CLOSED, GUESTMON_FAIL_NET};
    for (size_t index = 0u; index < sizeof lost / sizeof lost[0]; index++) {
        CHECK(test, desk_keys_setup_unlocked_qmp());
        CHECK(test, desk_keys_half_type());
        CHECK(test, desk_keys_lose_the_answer(GUEST_KEY_SPACE, lost[index]));
        CHECK(test, desk_app_half_typed(&keys_kit.app));
        CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_esc_down), 0u);
    }
}

static void t_desk_keys_a_lost_opening_key_leaves_the_number_half_typed(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_send(GUEST_KEY_CTRL, 1u, 50u) && desk_keys_send(GUEST_KEY_SHIFT, 1u, 51u));
    CHECK(test, desk_keys_lose_the_answer(GUEST_KEY_U, GUESTMON_FAIL_TIMEOUT));
    CHECK(test, desk_app_half_typed(&keys_kit.app));
}

static void t_desk_keys_a_space_waits_while_the_input_state_cannot_be_read(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    keys_kit.app.sel_input = EVHOST_NONE;
    CHECK(test, desk_keys_send(GUEST_KEY_SPACE, 1u, 92u));
    CHECK_EQ_U64(test, desk_app_word_waiting(&keys_kit.app), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"spc\""), 0u);
}

static const char keys_space_up[] = "\"data\":\"spc\"},\"down\":false";
static const char keys_tab_down[] = "\"data\":\"tab\"},\"down\":true";
static const char keys_tab_up[] = "\"data\":\"tab\"},\"down\":false";

static size_t desk_keys_place(const char *needle) {
    core_str_t sent = qmpsim_recorded(&keys_kit.qmp);
    size_t length = strlen(needle);
    for (size_t pos = 0u; pos + length <= sent.len; pos++) {
        if (memcmp(sent.ptr + pos, needle, length) == 0) return pos + 1u;
    }
    return 0u;
}

static bool desk_keys_stop_with_a_space_down(uint8_t focus) {
    if (!desk_keys_setup_unlocked_qmp() || !desk_keys_send(GUEST_KEY_SPACE, 1u, 90u)) return false;
    keys_kit.app.mon_focus = focus;
    desk_app_queue_cancel_monitor(&keys_kit.app);
    return desk_kit_run_turns(&keys_kit, 16u, 50u);
}

static void t_desk_keys_the_focus_leaves_before_a_space_comes_up(ctest_t *test) {
    CHECK(test, desk_keys_stop_with_a_space_down(DESK_FOCUS_UNCHECKED));
    CHECK(test, desk_keys_place(keys_tab_down) != 0u);
    CHECK(test, desk_keys_place(keys_tab_down) < desk_keys_place(keys_tab_up));
    CHECK(test, desk_keys_place(keys_tab_up) < desk_keys_place(keys_space_up));
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
}

static void t_desk_keys_a_space_on_the_field_just_comes_up(ctest_t *test) {
    CHECK(test, desk_keys_stop_with_a_space_down(DESK_FOCUS_ON_FIELD));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_tab_down), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_space_up), 1u);
}

static void t_desk_keys_no_space_up_while_the_focus_cannot_be_moved(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_send(GUEST_KEY_SPACE, 1u, 90u));
    keys_kit.qmp_refuse_tab = 1u;
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_kit_run_turns(&keys_kit, 40u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_space_up), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_tab_down), DESK_APP_RELEASE_TRIES);
}

static bool desk_keys_turn_until(const char *part) {
    for (uint32_t turn = 0u; turn < 40u; turn++) {
        if (desk_kit_count_qmp_substr(&keys_kit, part) != 0u) return true;
        if (!desk_kit_run_turns(&keys_kit, 1u, 1u)) return false;
    }
    return false;
}

static bool desk_keys_lose_and_find_the_monitor(void) {
    static const guestmon_down down = {.reason = 1u};
    evhost_delivery lost = {.head = {.kind = GUEST_GUESTMON_DOWN, .len = sizeof down}, .payload = (const unsigned char *)&down};
    evhost_delivery found = {.head = {.kind = GUEST_GUESTMON_UP, .len = 0u}, .payload = (const unsigned char *)&down};
    return desk_app_handle_driver(&keys_kit.app, &lost) && desk_app_handle_driver(&keys_kit.app, &found);
}

static void t_desk_keys_after_a_lost_monitor_the_focus_leaves_again(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_send(GUEST_KEY_SPACE, 1u, 90u));
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_keys_turn_until(keys_tab_up));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_space_up), 0u);
    CHECK(test, desk_keys_lose_and_find_the_monitor());
    CHECK(test, desk_kit_run_turns(&keys_kit, 16u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_tab_down), 2u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, keys_space_up), 1u);
}

static void t_desk_keys_after_a_restart_mid_chord_all_is_let_go(ctest_t *test) {
    unsigned char wanted[sizeof(guest_input_type_wanted) + 2u] = {0};
    guest_input_type_wanted head = {.text_bytes = 2u};
    memcpy(wanted, &head, sizeof head);
    memcpy(wanted + sizeof head, "Ab", 2u);
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_app_enqueue_host(&keys_kit.app, GUEST_INPUT_TYPE_WANTED, wanted, sizeof wanted));
    (void)desk_app_turn(&keys_kit.app);
    (void)desk_app_turn(&keys_kit.app);
    CHECK(test, desk_kit_restart(&keys_kit));
    keys_kit.keep_start_release = 1u;
    desk_kit_bring_qmp_up(&keys_kit);
    CHECK(test, desk_kit_run_turns(&keys_kit, 12u, 1000u));
    CHECK(test, desk_keys_place(keys_tab_up) != 0u);
    CHECK(test, desk_keys_place(keys_tab_up) < desk_keys_place(keys_space_up));
    CHECK(test, desk_kit_count_qmp_substr(&keys_kit, "\"data\":\"shift\"},\"down\":false") != 0u);
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
}

CTEST_SUITE("desk_root_typing_stops",
            {"desk_keys_after_a_lost_monitor_the_focus_leaves_again", t_desk_keys_after_a_lost_monitor_the_focus_leaves_again},
            {"desk_keys_after_a_restart_mid_chord_all_is_let_go", t_desk_keys_after_a_restart_mid_chord_all_is_let_go},
            {"desk_keys_the_focus_leaves_before_a_space_comes_up", t_desk_keys_the_focus_leaves_before_a_space_comes_up},
            {"desk_keys_a_space_on_the_field_just_comes_up", t_desk_keys_a_space_on_the_field_just_comes_up},
            {"desk_keys_no_space_up_while_the_focus_cannot_be_moved", t_desk_keys_no_space_up_while_the_focus_cannot_be_moved},
            {"desk_keys_a_space_waits_while_the_input_state_cannot_be_read", t_desk_keys_a_space_waits_while_the_input_state_cannot_be_read},
            {"desk_keys_a_lost_closing_key_leaves_the_number_half_typed", t_desk_keys_a_lost_closing_key_leaves_the_number_half_typed},
            {"desk_keys_a_lost_opening_key_leaves_the_number_half_typed", t_desk_keys_a_lost_opening_key_leaves_the_number_half_typed},
            {"desk_keys_a_failed_head_forgets_its_word", t_desk_keys_a_failed_head_forgets_its_word},
            {"desk_keys_the_wait_for_a_word_ignores_the_wall_clock",
             t_desk_keys_the_wait_for_a_word_ignores_the_wall_clock},
            {"desk_keys_a_stop_inside_a_number_sends_one_escape",
             t_desk_keys_a_stop_inside_a_number_sends_one_escape},
            {"desk_keys_no_escape_after_a_whole_number", t_desk_keys_no_escape_after_a_whole_number},
            {"desk_keys_nothing_is_pressed_when_the_focus_is_elsewhere", t_desk_keys_nothing_is_pressed_when_the_focus_is_elsewhere},
            {"desk_keys_a_number_is_not_begun_when_the_focus_moved", t_desk_keys_a_number_is_not_begun_when_the_focus_moved},
            {"desk_keys_a_space_waits_until_the_word_is_shown", t_desk_keys_a_space_waits_until_the_word_is_shown},
            {"desk_keys_a_space_is_never_pressed_without_an_answer", t_desk_keys_a_space_is_never_pressed_without_an_answer},
            {"desk_keys_a_late_answer_is_not_taken", t_desk_keys_a_late_answer_is_not_taken},
            {"desk_keys_half_a_word_or_a_wrong_field_stops", t_desk_keys_half_a_word_or_a_wrong_field_stops},
            {"desk_keys_no_escape_after_a_person_arrived", t_desk_keys_no_escape_after_a_person_arrived},
            {"desk_keys_no_escape_when_the_monitor_went_down", t_desk_keys_no_escape_when_the_monitor_went_down})
