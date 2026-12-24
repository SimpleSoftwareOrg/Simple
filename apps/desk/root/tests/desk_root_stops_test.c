#include <string.h>

#include "apps/desk/root/tests/desk_root_pages_kit.h"
#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum { STOPS_TURNS_MOST = 100, STOPS_RELEASE_TURNS = 30 };

typedef struct stops_step {
    uint8_t page_state;
    const char *part;
    const char *next;
} stops_step;

static const char stops_alt_down[] = "\"data\":\"alt\"},\"down\":true";
static const char stops_home_down[] = "\"data\":\"home\"},\"down\":true";
static const char stops_move[] = "\"axis\":\"x\"";
static const char stops_button_down[] = "\"button\":\"left\",\"down\":true";

static uint32_t stops_seen(const char *part) {
    if (part == stops_move) return desk_kit_count_target_moves(&pages_kit);
    return desk_kit_count_qmp_substr(&pages_kit, part);
}

static bool a_person_takes_the_release_back(void) {
    work_site_looking_set event = {.changed_time_us = 2, .person_id = 1u, .released = 0u, .sender = WORK_SENT_BY_HOST};
    site_rest_site_key(1u, event.site_key);
    memcpy(event.site_hash, pages_state()->site_hash, sizeof event.site_hash);
    return desk_app_push_input(&pages_kit.app, WORK_SITE_LOOKING_SET, &event, sizeof event) == DESK_APP_OK;
}

static bool nothing_is_pressed_after(size_t place) {
    static const char down[] = "\"down\":true";
    core_str_t sent = qmpsim_recorded(&pages_kit.qmp);
    return !desk_kit_has_bytes(sent.ptr + place, sent.len - place, down);
}

static bool run_up_to(const stops_step *step) {
    if (!pages_begin_released(&pages_good) || !pages_want() || !pages_until(step->page_state)) return false;
    for (uint32_t turn = 0u; turn < STOPS_TURNS_MOST && step->part != NULL; turn++) {
        if (stops_seen(step->part) != 0u) return pages_state()->page_state == step->page_state;
        if (!pages_turns(1u, 1u)) return false;
    }
    return step->part == NULL && stops_seen(step->next) == 0u;
}

static bool all_is_released_in_time(size_t place) {
    uint32_t before = pages_count(WORK_PAGE_RELEASED);
    if (!pages_turns(STOPS_RELEASE_TURNS, 100u) || pages_count(WORK_PAGE_RELEASED) != before + 1u) return false;
    size_t end = pages_sent();
    return pages_state()->active == 0u && pages_state()->ending == 0u && pages_turns(50u, 100u) && pages_no_more_input(end) &&
           nothing_is_pressed_after(place);
}

static bool the_next_run_opens_the_page(void) {
    return pages_command(DESK_CTL_REQ_CLEAR) && pages_command(DESK_CTL_REQ_LOOK) && pages_turns(10u, 1000u) && pages_want() &&
           pages_until(WORK_PAGE_STATE_LOADING);
}

static void stop_at(ctest_t *test, const stops_step *step) {
    CHECK(test, run_up_to(step));
    size_t place = pages_sent();
    CHECK(test, a_person_takes_the_release_back());
    CHECK(test, all_is_released_in_time(place));
    CHECK(test, the_next_run_opens_the_page());
}

static void t_stop_before_the_chord(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_PAGE, NULL, stops_alt_down});
}

static void t_stop_after_alt_is_down(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_PAGE, stops_alt_down, NULL});
}

static void t_stop_while_home_is_down(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_PAGE, stops_home_down, NULL});
}

static void t_stop_before_the_move(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_CLICK, NULL, stops_move});
}

static void t_stop_after_the_move(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_CLICK, stops_move, NULL});
}

static void t_stop_between_press_and_release(ctest_t *test) {
    stop_at(test, &(stops_step){WORK_PAGE_STATE_START_CLICK, stops_button_down, NULL});
}

static void restart_at(ctest_t *test, const stops_step *step) {
    CHECK(test, run_up_to(step));
    size_t place = pages_sent();
    CHECK(test, pages_restart());
    CHECK(test, pages_turns(60u, 100u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_state()->ending, 0);
    CHECK(test, nothing_is_pressed_after(place));
    CHECK(test, the_next_run_opens_the_page());
}

static void t_a_new_app_in_the_chord_leaves_nothing_behind(ctest_t *test) {
    restart_at(test, &(stops_step){WORK_PAGE_STATE_START_PAGE, stops_alt_down, NULL});
}

static void t_a_new_app_in_the_click_leaves_nothing_behind(ctest_t *test) {
    restart_at(test, &(stops_step){WORK_PAGE_STATE_START_CLICK, stops_move, NULL});
}

CTEST_SUITE("desk_root_stops",
            {"stop_before_the_chord", t_stop_before_the_chord},
            {"stop_after_alt_is_down", t_stop_after_alt_is_down},
            {"stop_while_home_is_down", t_stop_while_home_is_down},
            {"stop_before_the_move", t_stop_before_the_move},
            {"stop_after_the_move", t_stop_after_the_move},
            {"stop_between_press_and_release", t_stop_between_press_and_release},
            {"a_new_app_in_the_chord_leaves_nothing_behind", t_a_new_app_in_the_chord_leaves_nothing_behind},
            {"a_new_app_in_the_click_leaves_nothing_behind", t_a_new_app_in_the_click_leaves_nothing_behind})
