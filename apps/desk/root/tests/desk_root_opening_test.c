#include <string.h>

#include "apps/desk/root/tests/desk_root_pages_kit.h"
#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum { CLICK_MONITOR_WAITS_SHORT_MS = 2000, CLICK_MONITOR_WAITS_LONG_MS = 20000 };

static const char alt_down[] = "\"data\":\"alt\"},\"down\":true";
static const char alt_up[] = "\"data\":\"alt\"},\"down\":false";
static const char home_down[] = "\"data\":\"home\"},\"down\":true";
static const char home_up[] = "\"data\":\"home\"},\"down\":false";
static const char button_down[] = "\"button\":\"left\",\"down\":true";
static const char button_up[] = "\"button\":\"left\",\"down\":false";
static char start_page[2048];

static bool start_page_has(const char *part) {
    ports_kfs_t port = simfs_port(&pages_kit.guest_fs);
    size_t len = 0u;
    memset(start_page, 0, sizeof start_page);
    return port.ops->read_all(port.ctx, core_str_from_cstr("start.html"), start_page, sizeof start_page, &len) == PORTS_KFS_OK &&
           desk_kit_has_bytes(start_page, len, part);
}

static bool nothing_was_opened(size_t before) {
    return pages_no_more_input(before) && start_page_has("the old page") && pages_count(WORK_PAGE_LINK_WANTED) == 0u &&
           pages_count(WORK_PAGE_RELEASE_WANTED) == 0u;
}

static void t_all_goes_up_then_one_chord_and_one_click(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    size_t place = pages_sent();
    CHECK(test, pages_want());
    CHECK(test, pages_until(WORK_PAGE_STATE_LOADING));
    CHECK(test, pages_all_released(&place));
    CHECK(test, pages_next_input(&place, alt_down));
    CHECK(test, pages_next_input(&place, home_down));
    CHECK(test, pages_next_input(&place, home_up));
    CHECK(test, pages_next_input(&place, alt_up));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, button_down), 1);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, alt_down), 1);
    CHECK(test, start_page_has("https://marker-host.test.example/marker-path"));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_LINK_WANTED), 1);
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_LINK_WRITTEN), 1);
}

static bool until_alt_is_held(size_t *place) {
    for (uint32_t turn = 0u; turn < 100u; turn++) {
        size_t next = *place;
        if (pages_next_input(&next, alt_down)) {
            *place = next;
            return pages_no_more_input(next);
        }
        if (!pages_no_more_input(*place)) *place = next;
        if (!pages_turns(1u, 1u)) return false;
    }
    return false;
}

static void t_a_new_app_lets_go_of_alt_first(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    size_t place = pages_sent();
    CHECK(test, pages_want());
    CHECK(test, until_alt_is_held(&place));
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_START_PAGE);
    CHECK(test, pages_restart());
    CHECK(test, pages_no_more_input(place));
    CHECK(test, pages_turns(50u, 100u));
    CHECK(test, pages_all_released(&place));
    CHECK(test, pages_no_more_input(place));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
}

static void t_without_the_releases_nothing_begins(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    pages_kit.qmp_refuse_ups = 1000u;
    CHECK(test, pages_want());
    CHECK(test, pages_turns(40u, 100u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, alt_down), 0);
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_RELEASED), 0);
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_LINK_WANTED), 0);
    CHECK(test, pages_until(WORK_PAGE_STATE_RELEASES));
    CHECK(test, pages_command(DESK_CTL_REQ_CLEAR));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_CLEARED), 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_clear_reason=run_active"));
}

static void t_the_next_order_tries_again(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    pages_kit.qmp_refuse_ups = DESK_APP_RELEASE_TRIES;
    CHECK(test, pages_want());
    CHECK(test, pages_turns(40u, 100u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_RELEASED), 0);
    CHECK(test, pages_turns(60u, 100u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_RELEASE_WANTED), 2);
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_RELEASED), 1);
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, alt_down), 0);
}

static bool stops_before_the_chord(void) {
    return pages_want() && pages_turns(30u, 100u) && pages_state()->active == 0u && pages_last_run()->page_waits == 1u &&
           pages_count(WORK_PAGE_LINK_WRITTEN) == 1u && desk_kit_count_qmp_substr(&pages_kit, alt_down) == 0u &&
           start_page_has("the old page");
}

static void t_a_link_that_is_not_written_opens_nothing(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_put(&pages_kit.guest_fs, "hosts", "other-host.test.example\n"));
    CHECK(test, stops_before_the_chord());
    CHECK(test, pages_begin_released(&pages_good));
    pages_kit.app.config.link = (desk_opening_port){0};
    CHECK(test, stops_before_the_chord());
}

static void t_an_open_plan_waits_for_the_release_of_its_site(ctest_t *test) {
    CHECK(test, pages_begin(&pages_good));
    size_t before = pages_sent();
    CHECK(test, pages_want());
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_count(WORK_REJECTED), 1);
    CHECK(test, nothing_was_opened(before));
}

static bool release_as_the_host(void) {
    work_site_looking_set event = {.changed_time_us = 1, .person_id = 1u, .released = 1u, .sender = WORK_SENT_BY_HOST};
    site_rest_site_key(1u, event.site_key);
    memcpy(event.site_hash, pages_state()->site_hash, sizeof event.site_hash);
    return desk_app_push_input(&pages_kit.app, WORK_SITE_LOOKING_SET, &event, sizeof event) == DESK_APP_OK;
}

static void t_a_released_site_that_is_not_our_test_page_opens_nothing(ctest_t *test) {
    static const char other_plan[] =
        "deskplan local_form check_signed_in 2\nhost marker-host.example\nstart https://marker-host.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\n"
        "screen marker_screen /marker-path marker_control\nstep open marker_screen 8000\n";
    static const char other_site[] =
        "desksite local_form 1\nhost \"marker-host.example\" site \"MarkerReason\"\npath /marker-path\nform /marker-path stays\n";
    pages_files files = {other_plan, other_site, other_plan};
    CHECK(test, pages_begin(&files));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_put(&pages_kit.guest_fs, "hosts", "marker-host.example\n"));
    CHECK(test, release_as_the_host());
    size_t before = pages_sent();
    CHECK(test, pages_want());
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 1);
    CHECK_EQ_U64(test, pages_count(WORK_REJECTED), 1);
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK(test, nothing_was_opened(before));
}

static void t_a_plan_that_types_opens_nothing(ctest_t *test) {
    static const char typing_plan[] =
        "deskplan local_form create 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\ncontrol marker_gate button \"MarkerGate\"\n"
        "screen marker_screen /marker-path marker_control marker_gate\nstep open marker_screen 8000\n"
        "step type marker_control title\ncompare marker_control title\ngate marker_gate marker_screen 15000\n"
        "readback marker_screen marker_control\n";
    pages_files files = {typing_plan, pages_site, typing_plan};
    CHECK(test, pages_begin_released(&files));
    CHECK(test, strcmp(pages_kit.ctl.settings_error_reason, "") == 0);
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    size_t before = pages_sent();
    CHECK(test, pages_want());
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_count(WORK_REJECTED), 1);
    CHECK(test, nothing_was_opened(before));
}

static bool click_given_up_while_held(const char *held, uint32_t monitor_waits_ms) {
    if (!pages_begin_released(&pages_good) || !pages_want()) return false;
    pages_kit.app.guestmon_drv.timeout_ms = monitor_waits_ms;
    pages_kit.qmp_hold = held;
    if (!pages_until(WORK_PAGE_STATE_START_CLICK) || !pages_turns(3u, 1u) || pages_kit.qmp_held_id == 0u) return false;
    for (uint32_t turn = 0u; turn < 60u && pages_count(WORK_RUN_ENDED) == 0u; turn++) {
        if (!pages_turns(1u, 200u)) return false;
    }
    return pages_count(WORK_RUN_ENDED) == 1u;
}

static void check_no_late_press(ctest_t *test, uint32_t monitor_waits_ms, uint64_t answers_missed) {
    CHECK(test, click_given_up_while_held("\"axis\":\"x\"", monitor_waits_ms));
    CHECK_EQ_U64(test, pages_kit.app.guestmon_drv.counts.timeouts, answers_missed);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, button_down), 0);
    desk_kit_answer_held(&pages_kit);
    CHECK(test, pages_turns(30u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, button_down), 0);
}

static void t_a_click_given_up_before_the_press_never_arrives(ctest_t *test) {
    check_no_late_press(test, CLICK_MONITOR_WAITS_LONG_MS, 0u);
}

static void t_a_click_lost_with_the_monitor_never_arrives(ctest_t *test) {
    check_no_late_press(test, CLICK_MONITOR_WAITS_SHORT_MS, 1u);
}

static void t_a_click_given_up_after_the_press_is_let_go(ctest_t *test) {
    CHECK(test, click_given_up_while_held(button_down, CLICK_MONITOR_WAITS_LONG_MS));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, button_down), 1);
    uint32_t let_go = desk_kit_count_qmp_substr(&pages_kit, button_up);
    desk_kit_answer_held(&pages_kit);
    CHECK(test, pages_turns(30u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, button_down), 1);
    CHECK(test, desk_kit_count_qmp_substr(&pages_kit, button_up) > let_go);
}

static void t_only_the_host_app_says_released_or_written(ctest_t *test) {
    work_page_released released = {.request_num = 1u, .run_id = 1u};
    work_page_link_written written = {.request_num = 1u, .run_id = 1u, .answer = WORK_PAGE_LINK_GOOD};
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, desk_app_push_input(&pages_kit.app, WORK_PAGE_RELEASED, &released, sizeof released) != DESK_APP_OK);
    CHECK(test, desk_app_push_input(&pages_kit.app, WORK_PAGE_LINK_WRITTEN, &written, sizeof written) != DESK_APP_OK);
}

CTEST_SUITE("desk_root_opening",
            {"all_goes_up_then_one_chord_and_one_click", t_all_goes_up_then_one_chord_and_one_click},
            {"a_new_app_lets_go_of_alt_first", t_a_new_app_lets_go_of_alt_first},
            {"without_the_releases_nothing_begins", t_without_the_releases_nothing_begins},
            {"the_next_order_tries_again", t_the_next_order_tries_again},
            {"a_link_that_is_not_written_opens_nothing", t_a_link_that_is_not_written_opens_nothing},
            {"an_open_plan_waits_for_the_release_of_its_site", t_an_open_plan_waits_for_the_release_of_its_site},
            {"a_released_site_that_is_not_our_test_page_opens_nothing", t_a_released_site_that_is_not_our_test_page_opens_nothing},
            {"a_plan_that_types_opens_nothing", t_a_plan_that_types_opens_nothing},
            {"a_click_given_up_before_the_press_never_arrives", t_a_click_given_up_before_the_press_never_arrives},
            {"a_click_lost_with_the_monitor_never_arrives", t_a_click_lost_with_the_monitor_never_arrives},
            {"a_click_given_up_after_the_press_is_let_go", t_a_click_given_up_after_the_press_is_let_go},
            {"only_the_host_app_says_released_or_written", t_only_the_host_app_says_released_or_written})
