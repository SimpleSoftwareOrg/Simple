#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_asker.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum { ANNA = ACTS_BENCH_ANNA };

static bool agreed_and_heard(acts_asker *asker, uint64_t act, int64_t time_us) {
    bool agreed = acts_bench_agree(act, ANNA, time_us);
    acts_asker_hears(asker);
    return agreed;
}

static void t_the_end_of_an_earlier_question_does_not_close_the_new_one(ctest_t *test) {
    acts_asker asker = {.last_reference = 0};
    acts_asked wish = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    int64_t again_us = acts_bench_t0 + 5;
    uint64_t first;
    uint64_t second;
    wish.until_us = again_us;
    CHECK(test, acts_bench_open_with_people());
    first = acts_asker_ask(&asker, &wish, acts_bench_t0);
    wish.until_us = INT64_MAX;
    second = acts_asker_ask(&asker, &wish, again_us);
    CHECK_EQ_U64(test, acts_bench_said(first), ACTS_LATE);
    acts_asker_hears(&asker);
    CHECK(test, asker.waits && asker.closed == 0u);
    CHECK(test, agreed_and_heard(&asker, second, again_us) && acts_asker_ticks(&asker, again_us));
    CHECK_EQ_U64(test, asker.done, 1);
    CHECK(test, !acts_asker_ticks(&asker, again_us) && asker.done == 1u);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_a_yes_that_arrives_a_day_late_starts_nothing(ctest_t *test) {
    acts_asker asker = {.last_reference = 0};
    acts_asked wish = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    int64_t next_day_us = acts_bench_t0 + (int64_t)ACTS_BENCH_DAY_S * ACTS_BENCH_SECOND;
    uint64_t act;
    CHECK(test, acts_bench_open_with_people());
    act = acts_asker_ask(&asker, &wish, acts_bench_t0);
    CHECK(test, agreed_and_heard(&asker, act, acts_bench_t0) && asker.heard);
    CHECK(test, !acts_asker_ticks(&asker, next_day_us) && acts_asker_answer(&asker) == ACTS_USE_TOO_LATE);
    CHECK(test, !acts_asker_ticks(&asker, INT64_MIN) && acts_asker_answer(&asker) == ACTS_USE_NO_TIME);
    CHECK_EQ_U64(test, asker.done, 0);
}

static void t_a_yes_for_another_project_starts_nothing(ctest_t *test) {
    acts_asker asker = {.last_reference = 6};
    acts_asked wish = acts_bench_question(ACTS_NEW_VERSION, ACTS_PART_APPLICATION, 7);
    uint64_t act;
    wish.whose = ACTS_BENCH_TEAM;
    CHECK(test, acts_bench_open_with_people());
    act = acts_bench_ask(&wish);
    wish.whose = ACTS_BENCH_OTHER_TEAM;
    CHECK(test, acts_asker_ask(&asker, &wish, acts_bench_t0) != 0u && acts_bench_waiting()->count == 1u);
    CHECK(test, agreed_and_heard(&asker, act, acts_bench_t0) && asker.heard);
    CHECK(test, !acts_asker_ticks(&asker, acts_bench_t0) && asker.done == 0u);
    CHECK_EQ_I64(test, acts_asker_answer(&asker), ACTS_USE_OTHER_ACT);
}

static void t_a_tick_from_before_the_yes_starts_nothing(ctest_t *test) {
    acts_asker asker = {.last_reference = 0};
    acts_asked wish = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, 1);
    uint64_t act;
    CHECK(test, acts_bench_open_with_people());
    act = acts_asker_ask(&asker, &wish, acts_bench_t0);
    CHECK(test, !acts_asker_ticks(&asker, acts_bench_t0));
    CHECK(test, agreed_and_heard(&asker, act, acts_bench_t0) && asker.heard);
    CHECK_EQ_I64(test, acts_asker_answer(&asker), ACTS_USE_OLD_CLOCK);
    CHECK(test, acts_asker_ticks(&asker, acts_bench_t0) && asker.done == 1u);
}

CTEST_SUITE("acts_asker", {"the_end_of_an_earlier_question_does_not_close_the_new_one",
                           t_the_end_of_an_earlier_question_does_not_close_the_new_one},
            {"a_yes_that_arrives_a_day_late_starts_nothing", t_a_yes_that_arrives_a_day_late_starts_nothing},
            {"a_yes_for_another_project_starts_nothing", t_a_yes_for_another_project_starts_nothing},
            {"a_tick_from_before_the_yes_starts_nothing", t_a_tick_from_before_the_yes_starts_nothing})
