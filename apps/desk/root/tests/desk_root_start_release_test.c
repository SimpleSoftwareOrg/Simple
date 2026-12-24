#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

enum { LETGO_TURNS_MOST = 80, LETGO_ID = 1 };

static desk_root_kit letgo_kit;

static const char letgo_any[] = "\"input-send-event\"";
static const char letgo_down[] = "\"down\":true";
static const char letgo_away[] = "\"axis\":\"x\",\"value\":32511}";
static const char letgo_left_down[] = "\"button\":\"left\",\"down\":true";
static const char letgo_left_up[] = "\"button\":\"left\",\"down\":false";
static const char letgo_space_down[] = "\"data\":\"spc\"},\"down\":true";
static const char letgo_space_up[] = "\"data\":\"spc\"},\"down\":false";
static const char letgo_tab_down[] = "\"data\":\"tab\"},\"down\":true";

static size_t letgo_sent(void) {
    return qmpsim_recorded(&letgo_kit.qmp).len;
}

static size_t letgo_after(size_t from, const char *part) {
    core_str_t sent = qmpsim_recorded(&letgo_kit.qmp);
    size_t length = strlen(part);
    for (size_t place = from; place + length <= sent.len; place++) {
        if (memcmp(sent.ptr + place, part, length) == 0) return place;
    }
    return SIZE_MAX;
}

static bool letgo_unlock(void) {
    letgo_kit.keep_start_release = 1u;
    letgo_kit.auto_answer_landmark = 1u;
    desk_kit_bring_qmp_up(&letgo_kit);
    return desk_kit_run_turns(&letgo_kit, 6u, 100u) && desk_kit_finish_start(&letgo_kit) &&
           desk_kit_run_turns(&letgo_kit, 20u, 100u) && !desk_app_host_locked(&letgo_kit.app);
}

static bool letgo_open(void) {
    desk_kit_reset(&letgo_kit, 1800000000);
    return desk_kit_start(&letgo_kit) && desk_kit_configure_desk(&letgo_kit) && letgo_unlock();
}

static bool letgo_restart(uint32_t times) {
    for (uint32_t start = 0u; start < times; start++) {
        if (!desk_kit_restart(&letgo_kit)) return false;
    }
    return letgo_unlock();
}

static bool letgo_until(size_t from, const char *part) {
    for (uint32_t turn = 0u; turn < LETGO_TURNS_MOST; turn++) {
        if (letgo_after(from, part) != SIZE_MAX) return true;
        if (!desk_kit_run_turns(&letgo_kit, 1u, 1u)) return false;
    }
    return false;
}

static bool letgo_click(void) {
    guest_input_click_wanted click = {.pos_x = 400u, .pos_y = 300u, .button = GUEST_BTN_LEFT, .site_id = DESK_KIT_SITE_ID};
    size_t from = letgo_sent();
    return desk_app_enqueue_host(&letgo_kit.app, GUEST_INPUT_CLICK_WANTED, &click, sizeof click) &&
           letgo_until(from, letgo_left_down);
}

static bool letgo_type_a_space(void) {
    unsigned char wanted[sizeof(guest_input_type_wanted) + 2u] = {0};
    guest_input_type_wanted head = {.text_bytes = 2u};
    size_t from = letgo_sent();
    memcpy(wanted, &head, sizeof head);
    memcpy(wanted + sizeof head, "a ", 2u);
    return desk_app_enqueue_host(&letgo_kit.app, GUEST_INPUT_TYPE_WANTED, wanted, sizeof wanted) &&
           letgo_until(from, letgo_space_down);
}

static void letgo_expect_all_up(ctest_t *test, size_t from) {
    static const char *const ups[] = {
        "\"data\":\"alt\"},\"down\":false", "\"data\":\"alt_r\"},\"down\":false", "\"data\":\"ctrl\"},\"down\":false",
        "\"data\":\"shift\"},\"down\":false", "\"data\":\"home\"},\"down\":false", "\"data\":\"a\"},\"down\":false",
        "\"button\":\"right\",\"down\":false", "\"button\":\"middle\",\"down\":false",
    };
    size_t away = letgo_after(from, letgo_away);
    size_t first = letgo_after(from, letgo_any);
    CHECK(test, away != SIZE_MAX && first < away);
    CHECK(test, letgo_after(first + 1u, letgo_any) > away);
    CHECK(test, letgo_after(from, letgo_left_up) != SIZE_MAX && letgo_after(from, letgo_left_up) > away);
    for (size_t index = 0u; index < sizeof ups / sizeof ups[0]; index++) {
        CHECK(test, letgo_after(from, ups[index]) != SIZE_MAX && letgo_after(from, ups[index]) > away);
    }
}

static void t_every_start_lets_go_of_all_and_presses_nothing(ctest_t *test) {
    size_t from = 0u;
    CHECK(test, letgo_open());
    for (uint32_t start = 0u; start < 3u; start++) {
        letgo_expect_all_up(test, from);
        CHECK(test, letgo_after(from, letgo_space_up) != SIZE_MAX);
        CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&letgo_kit, letgo_down), 0u);
        CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&letgo_kit, letgo_away), start + 1u);
        from = letgo_sent();
        CHECK(test, letgo_restart(1u));
    }
    CHECK(test, letgo_click());
}

static void letgo_check_button(ctest_t *test, uint32_t restarts) {
    CHECK(test, letgo_open());
    CHECK(test, letgo_click());
    size_t from = letgo_sent();
    CHECK(test, letgo_restart(restarts));
    letgo_expect_all_up(test, from);
    CHECK_EQ_U64(test, letgo_after(from, letgo_down), SIZE_MAX);
    CHECK(test, letgo_click());
}

static void t_a_button_cut_by_a_restart_comes_up_away_from_the_target(ctest_t *test) {
    letgo_check_button(test, 1u);
}

static void t_a_button_cut_by_two_restarts_comes_up_away_from_the_target(ctest_t *test) {
    letgo_check_button(test, 2u);
}

static void letgo_check_space(ctest_t *test, uint32_t restarts) {
    CHECK(test, letgo_open());
    CHECK(test, letgo_type_a_space());
    size_t from = letgo_sent();
    CHECK(test, letgo_restart(restarts));
    letgo_expect_all_up(test, from);
    size_t tab = letgo_after(from, letgo_tab_down);
    size_t space = letgo_after(from, letgo_space_up);
    CHECK(test, tab != SIZE_MAX && space != SIZE_MAX && tab < space);
    CHECK_EQ_U64(test, letgo_after(space + 1u, letgo_space_up), SIZE_MAX);
    CHECK(test, !desk_app_keys_any(&letgo_kit.app.mon_keys_down));
}

static void t_a_space_cut_by_a_restart_comes_up_after_the_focus_left(ctest_t *test) {
    letgo_check_space(test, 1u);
}

static void t_a_space_cut_by_two_restarts_comes_up_after_the_focus_left(ctest_t *test) {
    letgo_check_space(test, 2u);
}

static void t_the_start_release_waits_while_a_person_has_the_console(ctest_t *test) {
    CHECK(test, letgo_open());
    CHECK(test, letgo_click());
    letgo_kit.lock_file_present = 1u;
    size_t from = letgo_sent();
    CHECK(test, desk_kit_restart(&letgo_kit));
    desk_kit_bring_qmp_up(&letgo_kit);
    CHECK(test, desk_kit_run_turns(&letgo_kit, 40u, 1000u));
    CHECK_EQ_U64(test, letgo_after(from, letgo_any), SIZE_MAX);
    CHECK_EQ_U64(test, letgo_kit.app.mon_start_release, 1u);
    letgo_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&letgo_kit, 40u, 1000u));
    CHECK(test, !desk_app_host_locked(&letgo_kit.app));
    letgo_expect_all_up(test, from);
}

static void t_a_run_that_ends_moves_away_before_the_button_comes_up(ctest_t *test) {
    static work_run_ended ended = {.run_id = LETGO_ID};
    evhost_delivery delivery = {.system = DESK_APP_SYSTEM, .head = {.kind = WORK_RUN_ENDED, .len = sizeof ended},
                                .payload = (const unsigned char *)&ended};
    CHECK(test, letgo_open());
    CHECK(test, letgo_click());
    size_t from = letgo_sent();
    CHECK(test, desk_app_deliver(&letgo_kit.app, &delivery));
    CHECK(test, desk_kit_run_turns(&letgo_kit, 12u, 50u));
    size_t away = letgo_after(from, letgo_away);
    CHECK(test, away != SIZE_MAX);
    CHECK(test, letgo_after(from, letgo_left_up) != SIZE_MAX && letgo_after(from, letgo_left_up) > away);
}

CTEST_SUITE("desk_root_start_release",
            {"every_start_lets_go_of_all_and_presses_nothing", t_every_start_lets_go_of_all_and_presses_nothing},
            {"a_button_cut_by_a_restart_comes_up_away", t_a_button_cut_by_a_restart_comes_up_away_from_the_target},
            {"a_button_cut_by_two_restarts_comes_up_away", t_a_button_cut_by_two_restarts_comes_up_away_from_the_target},
            {"a_space_cut_by_a_restart_waits_for_the_focus", t_a_space_cut_by_a_restart_comes_up_after_the_focus_left},
            {"a_space_cut_by_two_restarts_waits_for_the_focus", t_a_space_cut_by_two_restarts_comes_up_after_the_focus_left},
            {"the_start_release_waits_for_the_person", t_the_start_release_waits_while_a_person_has_the_console},
            {"a_run_that_ends_moves_away_before_the_button_up", t_a_run_that_ends_moves_away_before_the_button_comes_up})
