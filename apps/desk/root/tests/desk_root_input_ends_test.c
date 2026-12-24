#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

enum { ENDS_TURNS_MOST = 60, ENDS_BUTTON_DOWN = 1, ENDS_AFTER_MOVE = 2 };

static desk_root_kit ends_kit;

static const char ends_move[] = "\"axis\":\"x\"";
static const char ends_down[] = "\"button\":\"left\",\"down\":true";
static const char ends_up[] = "\"button\":\"left\",\"down\":false";

static bool ends_open(void) {
    desk_kit_reset(&ends_kit, 1800000000);
    if (!desk_kit_start(&ends_kit) || !desk_kit_configure_desk(&ends_kit)) return false;
    desk_kit_bring_qmp_up(&ends_kit);
    ends_kit.auto_answer_landmark = 1u;
    return desk_kit_run_turns(&ends_kit, 6u, 100u) && !desk_app_host_locked(&ends_kit.app);
}

static const input_state *ends_input(void) {
    return desk_app_selector_state(&ends_kit.app, ends_kit.app.sel_input, NULL);
}

static bool ends_click(void) {
    guest_input_click_wanted click = {.pos_x = 400u, .pos_y = 300u, .button = GUEST_BTN_LEFT, .site_id = DESK_KIT_SITE_ID};
    return desk_app_enqueue_host(&ends_kit.app, GUEST_INPUT_CLICK_WANTED, &click, sizeof click);
}

static bool ends_until(const char *part, uint32_t count) {
    for (uint32_t turn = 0u; turn < ENDS_TURNS_MOST; turn++) {
        if (desk_kit_count_qmp_substr(&ends_kit, part) >= count) return true;
        if (!desk_kit_run_turns(&ends_kit, 1u, 1u)) return false;
    }
    return false;
}

static bool ends_click_up_to(uint32_t place) {
    return ends_open() && ends_click() && ends_until(place == ENDS_BUTTON_DOWN ? ends_down : ends_move, 1u) &&
           ends_input()->active_kind == INPUT_ACTIVE_CLICK;
}

static void ends_check_rest_and_next(ctest_t *test, uint32_t pressed) {
    CHECK_EQ_U64(test, ends_input()->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_down), pressed);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_up), pressed);
    CHECK(test, ends_click());
    CHECK(test, desk_kit_run_turns(&ends_kit, 20u, 50u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_down), pressed + 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_up), pressed + 1u);
    CHECK_EQ_U64(test, ends_input()->active_kind, INPUT_ACTIVE_IDLE);
}

static void ends_lock_at(ctest_t *test, uint32_t place) {
    CHECK(test, ends_click_up_to(place));
    ends_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&ends_kit, 4u, 1000u));
    CHECK(test, desk_app_host_locked(&ends_kit.app));
    ends_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&ends_kit, 10u, 1000u));
    CHECK(test, !desk_app_host_locked(&ends_kit.app));
}

static void t_the_lock_after_the_move_ends_the_click(ctest_t *test) {
    ends_lock_at(test, ENDS_AFTER_MOVE);
    ends_check_rest_and_next(test, desk_kit_count_qmp_substr(&ends_kit, ends_down));
}

static void t_the_lock_while_the_button_is_down_lets_it_go(ctest_t *test) {
    ends_lock_at(test, ENDS_BUTTON_DOWN);
    ends_check_rest_and_next(test, 1u);
}

static bool ends_deliver(uint16_t kind, const void *payload, uint32_t len) {
    static unsigned char bytes[256];
    evhost_delivery delivery = {.system = DESK_APP_SYSTEM, .head = {.kind = kind, .len = len}, .payload = bytes};
    if (len > sizeof bytes) return false;
    memcpy(bytes, payload, len);
    return desk_app_deliver(&ends_kit.app, &delivery);
}

static void t_the_lock_during_a_chord_ends_it(ctest_t *test) {
    static const guest_input_key_wanted wanted = {.key_code = GUEST_KEY_TAB, .modifiers = GUEST_MOD_SHIFT};
    CHECK(test, ends_open());
    CHECK(test, desk_app_enqueue_host(&ends_kit.app, GUEST_INPUT_KEY_WANTED, &wanted, sizeof wanted));
    CHECK(test, ends_until("\\"data\\":\\"shift\\"},\\"down\\":true", 1u));
    CHECK_EQ_U64(test, ends_input()->active_kind, INPUT_ACTIVE_KEY);
    ends_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&ends_kit, 4u, 1000u));
    ends_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&ends_kit, 10u, 1000u));
    ends_check_rest_and_next(test, 0u);
    CHECK(test, !desk_app_keys_any(&ends_kit.app.mon_keys_down));
}

static void t_the_monitor_going_down_ends_the_click(ctest_t *test) {
    guest_monitor_down down = {.session_num = 1u, .reason = 1u};
    CHECK(test, ends_click_up_to(ENDS_BUTTON_DOWN));
    desk_app_queue_cancel_monitor(&ends_kit.app);
    CHECK(test, desk_app_enqueue_host(&ends_kit.app, GUEST_MONITOR_DOWN, &down, sizeof down));
    CHECK(test, desk_kit_run_turns(&ends_kit, 12u, 50u));
    ends_check_rest_and_next(test, 1u);
}

static void ends_run_ends_at(ctest_t *test, uint32_t place, uint32_t pressed) {
    static const work_run_ended ended = {.run_id = 1u};
    CHECK(test, ends_click_up_to(place));
    CHECK(test, ends_deliver(WORK_RUN_ENDED, &ended, sizeof ended));
    CHECK(test, desk_kit_run_turns(&ends_kit, 12u, 50u));
    ends_check_rest_and_next(test, pressed);
}

static void t_a_run_that_ends_after_the_move_presses_nothing(ctest_t *test) {
    ends_run_ends_at(test, ENDS_AFTER_MOVE, 0u);
}

static void t_a_run_that_ends_while_the_button_is_down_lets_it_go(ctest_t *test) {
    ends_run_ends_at(test, ENDS_BUTTON_DOWN, 1u);
}

static uint32_t ends_parts_left(void) {
    const desk_app *app = &ends_kit.app;
    uint32_t parts = app->mon_active_kind == DESK_MON_NONE || app->mon_active_kind == DESK_MON_SHOT ? 0u : 1u;
    for (uint32_t idx = 0u; idx < app->mon_count; idx++) {
        parts += app->mon_q[(app->mon_head + idx) % DESK_APP_QUEUE_CAP].kind != DESK_MON_SHOT;
    }
    return parts;
}

static bool ends_click_behind_a_picture(void) {
    static const desk_app_mon_req picture = {.kind = DESK_MON_SHOT};
    desk_app *app = &ends_kit.app;
    if (!ends_open() || !desk_app_enqueue_mon(app, &picture) || !desk_app_enqueue_mon(app, &picture) || !ends_click()) return false;
    for (uint32_t turn = 0u; turn < 4u && ends_parts_left() == 0u; turn++) {
        if (!desk_kit_run_turns(&ends_kit, 1u, 1u)) return false;
    }
    return ends_parts_left() == 1u && app->mon_q[app->mon_head].kind == DESK_MON_SHOT;
}

static void t_a_click_behind_a_picture_does_not_go_out_after_released(ctest_t *test) {
    static const work_page_release_wanted wanted = {.request_num = 1u, .run_id = 1u, .state = WORK_PAGE_STATE_RELEASE_FIRST};
    CHECK(test, ends_click_behind_a_picture());
    CHECK(test, ends_deliver(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted));
    CHECK(test, desk_kit_run_turns(&ends_kit, 40u, 50u));
    CHECK_EQ_U64(test, ends_kit.app.opening.release_wanted, 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_move), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&ends_kit, ends_down), 0u);
}

static bool ends_released_only_at_rest(void) {
    for (uint32_t turn = 0u; turn < ENDS_TURNS_MOST; turn++) {
        if (ends_kit.app.opening.release_wanted == 0u) return ends_parts_left() == 0u && ends_input()->active_kind == INPUT_ACTIVE_IDLE;
        if (!desk_kit_run_turns(&ends_kit, 1u, 1u)) return false;
    }
    return false;
}

static void t_released_is_said_only_when_no_part_is_left(ctest_t *test) {
    static const work_page_release_wanted wanted = {.request_num = 1u, .run_id = 1u, .state = WORK_PAGE_STATE_RELEASE_FIRST};
    CHECK(test, ends_click_behind_a_picture());
    CHECK(test, ends_deliver(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, ends_kit.app.opening.release_wanted, 1u);
    CHECK_EQ_U64(test, ends_parts_left(), 1u);
    CHECK(test, ends_released_only_at_rest());
}

static void t_a_new_app_ends_the_click(ctest_t *test) {
    CHECK(test, ends_click_up_to(ENDS_AFTER_MOVE));
    uint32_t pressed = desk_kit_count_qmp_substr(&ends_kit, ends_down);
    CHECK(test, desk_kit_restart(&ends_kit));
    desk_kit_bring_qmp_up(&ends_kit);
    CHECK(test, desk_kit_run_turns(&ends_kit, 12u, 1000u));
    CHECK(test, !desk_app_host_locked(&ends_kit.app));
    ends_check_rest_and_next(test, pressed);
}

CTEST_SUITE("desk_root_input_ends",
            {"the_lock_during_a_chord_ends_it", t_the_lock_during_a_chord_ends_it},
            {"the_lock_after_the_move_ends_the_click", t_the_lock_after_the_move_ends_the_click},
            {"the_lock_while_the_button_is_down_lets_it_go", t_the_lock_while_the_button_is_down_lets_it_go},
            {"the_monitor_going_down_ends_the_click", t_the_monitor_going_down_ends_the_click},
            {"a_run_that_ends_after_the_move_presses_nothing", t_a_run_that_ends_after_the_move_presses_nothing},
            {"a_run_that_ends_while_the_button_is_down_lets_it_go", t_a_run_that_ends_while_the_button_is_down_lets_it_go},
            {"a_click_behind_a_picture_does_not_go_out_after_released", t_a_click_behind_a_picture_does_not_go_out_after_released},
            {"released_is_said_only_when_no_part_is_left", t_released_is_said_only_when_no_part_is_left},
            {"a_new_app_ends_the_click", t_a_new_app_ends_the_click})
