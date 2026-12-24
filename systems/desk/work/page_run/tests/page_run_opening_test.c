#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

static uint32_t page_opening_acts(void) {
    work_guest_key_wanted key;
    work_guest_click_wanted click;
    return (uint32_t)page_bench_said(WORK_GUEST_KEY_WANTED, &key, sizeof key) + (uint32_t)page_bench_said(WORK_GUEST_CLICK_WANTED, &click, sizeof click);
}

static void t_the_releases_come_before_everything(ctest_t *test) {
    work_page_release_wanted wanted;
    CHECK(test, page_bench_start());
    CHECK(test, page_bench_said(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.state, WORK_PAGE_STATE_RELEASE_FIRST);
    CHECK_EQ_U64(test, wanted.request_num, page_bench_state()->open_num);
    CHECK_EQ_U64(test, wanted.run_id, page_bench_state()->run_id);
    CHECK_EQ_U64(test, page_opening_acts(), 0u);
}

static void t_the_link_is_asked_for_with_both_hashes(ctest_t *test) {
    work_page_link_wanted wanted;
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    memset(plan_hash, PAGE_BENCH_PLAN, sizeof plan_hash);
    memset(site_hash, PAGE_BENCH_SITE, sizeof site_hash);
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LINK));
    CHECK(test, page_bench_said(WORK_PAGE_LINK_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_MEM(test, wanted.plan_hash, WORK_HASH_BYTES, plan_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, wanted.site_hash, WORK_HASH_BYTES, site_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, wanted.request_num, page_bench_state()->open_num);
    CHECK_EQ_U64(test, page_opening_acts(), 0u);
}

static void t_the_start_page_is_opened_once(ctest_t *test) {
    work_guest_key_wanted key;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_PAGE));
    CHECK(test, page_bench_said(WORK_GUEST_KEY_WANTED, &key, sizeof key));
    CHECK_EQ_U64(test, key.key_code, GUEST_KEY_HOME);
    CHECK_EQ_U64(test, key.modifiers, GUEST_MOD_ALT);
    CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_ACT_LIMIT_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, page_opening_acts(), 0u);
    CHECK_EQ_I64(test, page_bench_taken(), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_START_PAUSE);
}

static void t_the_link_is_looked_at_with_its_point_and_pressed_once(ctest_t *test) {
    page_run_spot link = page_bench_link();
    work_page_asked asked;
    work_guest_click_wanted click;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_LOOK));
    CHECK(test, page_bench_said(WORK_PAGE_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question, PAGEREAD_KIND_LOCATE);
    CHECK_EQ_U64(test, asked.flags, WORK_PAGE_ASKED_START_PAGE | WORK_PAGE_ASKED_AT);
    CHECK_EQ_U64(test, asked.at_x, link.point_x);
    CHECK_EQ_U64(test, asked.at_y, link.point_y);
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_CLICK));
    CHECK(test, page_bench_said(WORK_GUEST_CLICK_WANTED, &click, sizeof click));
    CHECK_EQ_U64(test, click.pos_x, link.point_x);
    CHECK_EQ_U64(test, click.pos_y, link.point_y);
    CHECK_EQ_U64(test, click.button, 1u);
    CHECK_EQ_I64(test, page_bench_taken(), EVTEST_OK);
    CHECK(test, page_bench_said(WORK_PAGE_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question, PAGEREAD_KIND_SCREEN);
    CHECK_EQ_U64(test, asked.flags, 0u);
    CHECK_EQ_U64(test, page_opening_acts(), 0u);
}

static void t_a_covered_link_is_looked_at_again_and_then_stops(ctest_t *test) {
    page_run_spot link = page_bench_link();
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_FIND));
    CHECK_EQ_I64(test, page_bench_found(PAGEREAD_NO, &link), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_START_LOOK);
    CHECK_EQ_I64(test, page_bench_found(PAGEREAD_NO, &link), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_ANSWER, PAGEREAD_NO));
    CHECK_EQ_U64(test, page_opening_acts(), 0u);
}

static void page_opening_waits(ctest_t *test, uint8_t outcome) {
    page_run_spot nowhere = {0};
    uint32_t looks = 0u;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_FIND));
    while (looks < PAGE_BENCH_WAIT_MS / 1000 && page_bench_state()->active != 0u) {
        CHECK_EQ_I64(test, page_bench_found(outcome, &nowhere), EVTEST_OK);
        looks++;
        if (page_bench_state()->active != 0u) {
            CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_START_PAUSE);
            CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_LOOK_PAUSE_TICKS), EVTEST_OK);
        }
    }
    CHECK(test, looks > 2u);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_NOT_THERE, outcome));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON));
}

static void t_the_start_page_may_take_its_time_and_no_more(ctest_t *test) {
    page_opening_waits(test, PAGEREAD_NONE);
    page_opening_waits(test, PAGEREAD_WRONG_ADDRESS);
}

static void t_the_opening_never_comes_back_in_a_run(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.steps = 2u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_through());
    for (uint32_t look = 0; look < 4u; look++) {
        CHECK(test, page_bench_state()->page_state <= WORK_PAGE_STATE_LOOK);
        CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
        CHECK_EQ_U64(test, page_opening_acts(), 0u);
        CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_LOOK_PAUSE_TICKS), EVTEST_OK);
        CHECK_EQ_U64(test, page_opening_acts(), 0u);
    }
    CHECK_EQ_U64(test, page_bench_state()->active, 0u);
}

static void t_a_slow_opening_takes_nothing_from_the_page(ctest_t *test) {
    uint32_t most_s = PAGE_BENCH_WAIT_MS / 1000;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_CLICK));
    CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_ACT_LIMIT_S - 1), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_taken(), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOADING);
    CHECK_EQ_U64(test, page_bench_state()->waited_s, 0u);
    for (uint32_t second = 0u; second < most_s; second++) {
        CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_WRONG_ADDRESS), EVTEST_OK);
        CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOAD_PAUSE);
        CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_WRONG_ADDRESS), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 0u);
}

CTEST_SUITE("page_run_opening",
            {"the_releases_come_before_everything", t_the_releases_come_before_everything},
            {"the_link_is_asked_for_with_both_hashes", t_the_link_is_asked_for_with_both_hashes},
            {"the_start_page_is_opened_once", t_the_start_page_is_opened_once},
            {"the_link_is_looked_at_with_its_point_and_pressed_once", t_the_link_is_looked_at_with_its_point_and_pressed_once},
            {"a_covered_link_is_looked_at_again_and_then_stops", t_a_covered_link_is_looked_at_again_and_then_stops},
            {"the_start_page_may_take_its_time_and_no_more", t_the_start_page_may_take_its_time_and_no_more},
            {"the_opening_never_comes_back_in_a_run", t_the_opening_never_comes_back_in_a_run},
            {"a_slow_opening_takes_nothing_from_the_page", t_a_slow_opening_takes_nothing_from_the_page})
