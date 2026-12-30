#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, DAY = RELBOOK_STORY_DAY, OTHERS = 2000, PLACES = 17, FAR = 1000 };

typedef struct telling {
    uint32_t place;
    uint32_t crash;
    uint32_t moved;
    uint32_t told;
    uint32_t ended;
    bool holds;
} telling;

static void listen(telling *story) {
    story->moved += relbook_bench_count(RELBOOK_BENCH_MOVED);
    story->told += relbook_bench_count(RELBOOK_BENCH_YES_WANTED);
    story->ended += relbook_bench_count(RELBOOK_BENCH_ENDED);
}

static void after(telling *story, bool stepped) {
    story->holds = story->holds && stepped;
    listen(story);
    if (story->place++ != story->crash) return;
    story->holds = story->holds && relbook_bench_restart();
    listen(story);
}

static telling tell(uint32_t crash) {
    relbook_story second = relbook_story_of(2, relbook_story_usual);
    relbook_story first = relbook_story_of(1, relbook_story_usual);
    telling story = {.crash = crash, .holds = relbook_bench_open()};
    second.before = first.after;
    after(&story, relbook_story_runs(RELBOOK_STORY_PROJECT, "till", first.before, 0));
    after(&story, relbook_story_hold(2, 1, RELEASE_FROZEN_BY_PERSON));
    after(&story, relbook_story_order(&first));
    after(&story, relbook_story_ready(1));
    after(&story, relbook_story_order(&second));
    after(&story, relbook_story_answer(1, 200, 0));
    after(&story, relbook_story_found(1, ASKER));
    after(&story, relbook_story_ready(1));
    after(&story, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    after(&story, relbook_story_ready(1));
    after(&story, relbook_story_tick(DAY));
    after(&story, relbook_story_answer(1, 5, RELEASE_JUDGED_TOO_FEW));
    after(&story, relbook_story_yes(1, 4, 51, RELEASE_PRESS));
    after(&story, relbook_story_ready(1));
    after(&story, relbook_story_ready(2));
    after(&story, relbook_story_runs(RELBOOK_STORY_PROJECT, "till", 9, first.after));
    after(&story, relbook_story_hold(2, 0, RELEASE_FROZEN_BY_PERSON));
    return story;
}

static void t_a_restart_in_every_state_goes_on_there(ctest_t *test) {
    for (uint32_t crash = 0; crash <= PLACES; crash++) {
        telling story = tell(crash);
        CHECK(test, story.holds);
        CHECK_EQ_U64(test, story.place, PLACES);
        CHECK_EQ_U64(test, story.moved, 5);
        CHECK_EQ_U64(test, story.told, 3);
        CHECK_EQ_U64(test, story.ended, 1);
        CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
        CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_SHADOW);
        CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 9);
        CHECK(test, !relbook_held(relbook_bench_book(), 2));
        CHECK(test, relbook_bench_refolds());
    }
}

static void t_the_day_is_counted_across_a_restart(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK_EQ_U64(test, relbook_bench_wake_s(), RELBOOK_STORY_HOUR);
    CHECK(test, relbook_story_tick(DAY - 5));
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 5);
    CHECK(test, relbook_bench_restart());
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 5);
    CHECK(test, relbook_story_tick(4));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_tick(1));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_ASKED_WORDS);
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 0);
}

static void t_an_unknown_time_lets_no_day_pass(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    relbook_bench_set_time(INT64_MIN);
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 60);
    relbook_bench_set_time(relbook_bench_t0 + FAR);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_tick(DAY - 1));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_tick(1));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_ASKED_WORDS);
}

static void t_a_clock_that_goes_back_lets_no_day_pass(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    relbook_bench_set_time(relbook_bench_t0 - (int64_t)DAY * FAR * FAR);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
}

static void t_the_probe_names_the_clock(ctest_t *test) {
    CHECK_EQ_STR(test, relbook_clock_probe.selector, "relbook.clock");
    CHECK_EQ_U64(test, relbook_clock_probe.wake_offset, offsetof(relbook_clock, wake_s));
    CHECK(test, relbook_clock_probe.need == relbook_need_view);
}

CTEST_SUITE("relbook_restart", {"a_restart_in_every_state_goes_on_there", t_a_restart_in_every_state_goes_on_there},
            {"the_day_is_counted_across_a_restart", t_the_day_is_counted_across_a_restart},
            {"an_unknown_time_lets_no_day_pass", t_an_unknown_time_lets_no_day_pass},
            {"a_clock_that_goes_back_lets_no_day_pass", t_a_clock_that_goes_back_lets_no_day_pass},
            {"the_probe_names_the_clock", t_the_probe_names_the_clock})
