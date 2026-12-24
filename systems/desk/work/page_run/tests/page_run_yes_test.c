#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/page_run/tests/page_run_acting.h"

static bool acting_said_job(uint8_t why) {
    return page_bench_stopped(WORK_PAGE_WHY_JOB, why) && page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_PERSON) && page_bench_releases(1u);
}

static bool acting_refused(uint8_t why) {
    work_rejected event;
    return page_bench_want(ACTING_PLAN) == EVTEST_OK && page_bench_said(WORK_REJECTED, &event, sizeof event) && event.reason == WORK_REJECT_NO_YES &&
           event.detail == why && page_bench_state()->active == 0u && page_bench_count() == 1u;
}

static void t_a_plan_that_acts_starts_with_a_yes_only(ctest_t *test) {
    CHECK(test, page_bench_open());
    CHECK(test, acting_load(1u));
    CHECK(test, acting_refused(WORK_YES_WHY_NOT_GIVEN));
    CHECK(test, acting_give(1u, 0));
    CHECK_EQ_I64(test, page_bench_want(ACTING_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1u);
}

static void t_a_page_that_is_not_ours_starts_nothing(ctest_t *test) {
    CHECK(test, page_bench_open());
    CHECK(test, acting_load(0u));
    CHECK(test, acting_give(1u, 0));
    CHECK(test, acting_refused(WORK_YES_WHY_SWITCHED_OFF));
}

static void t_the_yes_is_asked_before_the_page_and_the_first_change(ctest_t *test) {
    uint8_t befores[4] = {0};
    uint32_t asked = 0u;
    uint32_t clicks = 0u;
    work_yes_wanted wanted;
    work_guest_click_wanted click;
    CHECK(test, acting_start());
    for (uint32_t idx = 0u; idx < 60u && page_bench_state()->active == 1u; idx++) {
        CHECK(test, acting_step());
        if (page_bench_said(WORK_YES_WANTED, &wanted, sizeof wanted) && asked < 4u) {
            CHECK_EQ_U64(test, clicks, asked);
            befores[asked++] = wanted.before;
        }
        clicks += acting_clicked(&click) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, asked, 2u);
    CHECK_EQ_U64(test, befores[0], WORK_YES_BEFORE_OPEN);
    CHECK_EQ_U64(test, befores[1], WORK_YES_BEFORE_CHANGE);
    CHECK_EQ_U64(test, clicks, 3u);
    CHECK(test, page_bench_ended(WORK_RESULT_DONE, WORK_STOP_NONE, WORK_NEXT_NONE));
}

static void t_taken_back_ends_the_run_in_every_state(ctest_t *test) {
    static const uint8_t states[] = {
        WORK_PAGE_STATE_LOADING, WORK_PAGE_STATE_LOOK_PAUSE, WORK_PAGE_STATE_LOOK, WORK_PAGE_STATE_RELEASE_FIRST, WORK_PAGE_STATE_FIND,
        WORK_PAGE_STATE_SPOT, WORK_PAGE_STATE_SPOT_PAUSE, WORK_PAGE_STATE_SPOT_AGAIN, WORK_PAGE_STATE_CLICK, WORK_PAGE_STATE_LINK,
        WORK_PAGE_STATE_START_PAGE, WORK_PAGE_STATE_START_PAUSE, WORK_PAGE_STATE_START_FIND, WORK_PAGE_STATE_START_LOOK,
        WORK_PAGE_STATE_START_LOOK_PAUSE, WORK_PAGE_STATE_START_LOOK_AGAIN, WORK_PAGE_STATE_START_CLICK};
    work_guest_click_wanted click;
    for (size_t idx = 0u; idx < sizeof states; idx++) {
        CHECK(test, acting_reach(states[idx]));
        CHECK(test, acting_give(0u, 0));
        CHECK(test, acting_said_job(WORK_YES_WHY_TAKEN_BACK));
        CHECK(test, !acting_clicked(&click));
    }
}

static void t_a_yes_that_ended_presses_nothing(ctest_t *test) {
    static const uint8_t states[] = {WORK_PAGE_STATE_START_LOOK_AGAIN, WORK_PAGE_STATE_SPOT_AGAIN};
    work_guest_click_wanted click;
    for (size_t idx = 0u; idx < sizeof states; idx++) {
        CHECK(test, acting_reach(states[idx]));
        page_bench_clock(ACTING_YES_S);
        CHECK(test, acting_step());
        CHECK(test, !acting_clicked(&click));
        CHECK(test, acting_said_job(WORK_YES_WHY_OVER));
    }
}

static void t_an_old_yes_presses_nothing(ctest_t *test) {
    static const uint8_t states[] = {WORK_PAGE_STATE_START_LOOK_AGAIN, WORK_PAGE_STATE_SPOT_AGAIN};
    static const int64_t clocks[] = {PAGE_RUN_YES_GOOD_S - 1, PAGE_RUN_YES_GOOD_S, -1};
    work_guest_click_wanted click;
    for (size_t idx = 0u; idx < sizeof states * 3u; idx++) {
        CHECK(test, acting_reach(states[idx / 3u]));
        page_bench_clock(clocks[idx % 3u]);
        CHECK(test, acting_step());
        CHECK_EQ_U64(test, acting_clicked(&click), idx % 3u == 0u);
        CHECK_EQ_U64(test, page_bench_state()->active, idx % 3u == 0u);
    }
}

static void t_ticks_age_a_yes_when_the_clock_stands_still(ctest_t *test) {
    work_guest_click_wanted click;
    clock_tick tick = {.missed = PAGE_RUN_YES_GOOD_S};
    CHECK(test, acting_reach(WORK_PAGE_STATE_SPOT_PAUSE));
    CHECK_EQ_I64(test, page_bench_event(PAGE_BENCH_TICK, &tick, sizeof tick), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_SPOT_PAUSE);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_SPOT_AGAIN);
    CHECK(test, acting_step());
    CHECK(test, !acting_clicked(&click));
    CHECK(test, acting_said_job(WORK_YES_WHY_OVER));
}

static bool acting_second_click_at(int64_t second) {
    bool good = acting_reach(WORK_PAGE_STATE_CLICK);
    while (good && page_bench_state()->active == 1u && page_bench_state()->page_state != WORK_PAGE_STATE_SPOT_AGAIN) good = acting_step();
    page_bench_clock(second);
    return good && acting_step();
}

static void t_after_the_first_act_the_yes_holds_to_its_end(ctest_t *test) {
    work_guest_click_wanted click;
    CHECK(test, acting_second_click_at(PAGE_RUN_YES_GOOD_S * 3));
    CHECK(test, acting_clicked(&click));
    CHECK(test, acting_second_click_at(ACTING_YES_S));
    CHECK(test, !acting_clicked(&click));
    CHECK(test, acting_said_job(WORK_YES_WHY_OVER));
}

static void t_a_content_changed_after_the_yes_starts_nothing(ctest_t *test) {
    work_site_start_allowed event = {.site_id = PAGE_BENCH_SITE_ID};
    work_rejected refused;
    memset(event.playbook_hash, ACTING_PLAN, sizeof event.playbook_hash);
    memset(event.content_hash, ACTING_CONTENT + 1, sizeof event.content_hash);
    CHECK(test, acting_ready());
    CHECK_EQ_I64(test, page_bench_event(WORK_SITE_START_ALLOWED, &event, sizeof event), EVTEST_OK);
    CHECK(test, page_bench_said(WORK_REJECTED, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.detail, WORK_YES_WHY_OTHER_TEXT);
    CHECK_EQ_U64(test, page_bench_state()->active, 0u);
}

static void t_only_the_answer_that_was_asked_for_goes_on(ctest_t *test) {
    static page_run_state state;
    const work_yes_answered good = {.request_num = 5u, .before = WORK_YES_BEFORE_OPEN, .yes = 1u};
    work_yes_answered other[4] = {good, good, good, good};
    other[0].request_num = 4u;
    other[1].before = WORK_YES_BEFORE_CHANGE;
    other[2].yes = 0u;
    other[3].yes = 2u;
    state.page_state = WORK_PAGE_STATE_MAY_OPEN;
    state.open_num = 5u;
    CHECK_EQ_U64(test, page_run_after_yes_answer(&state, &good).page_state, WORK_PAGE_STATE_START_LOOK_PAUSE);
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        page_run_next next = page_run_after_yes_answer(&state, &other[idx]);
        CHECK_EQ_U64(test, next.verb, PAGE_RUN_STOP);
        CHECK_EQ_U64(test, next.why, idx < 2u ? WORK_PAGE_WHY_ANSWER_NUMBER : WORK_PAGE_WHY_JOB);
    }
    state.page_state = WORK_PAGE_STATE_LOOK;
    CHECK_EQ_U64(test, page_run_after_yes_answer(&state, &good).verb, PAGE_RUN_STOP);
}

CTEST_SUITE("page_run_yes",
            {"only_the_answer_that_was_asked_for_goes_on", t_only_the_answer_that_was_asked_for_goes_on},
            {"a_plan_that_acts_starts_with_a_yes_only", t_a_plan_that_acts_starts_with_a_yes_only},
            {"a_page_that_is_not_ours_starts_nothing", t_a_page_that_is_not_ours_starts_nothing},
            {"the_yes_is_asked_before_the_page_and_the_first_change", t_the_yes_is_asked_before_the_page_and_the_first_change},
            {"taken_back_ends_the_run_in_every_state", t_taken_back_ends_the_run_in_every_state},
            {"a_yes_that_ended_presses_nothing", t_a_yes_that_ended_presses_nothing},
            {"an_old_yes_presses_nothing", t_an_old_yes_presses_nothing},
            {"ticks_age_a_yes_when_the_clock_stands_still", t_ticks_age_a_yes_when_the_clock_stands_still},
            {"after_the_first_act_the_yes_holds_to_its_end", t_after_the_first_act_the_yes_holds_to_its_end},
            {"a_content_changed_after_the_yes_starts_nothing", t_a_content_changed_after_the_yes_starts_nothing})
