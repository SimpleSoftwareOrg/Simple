#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/mod/declare/tests/declare_fixture.h"

enum { LONG_TICKS = 130 };

static uint32_t accepted_rows(void) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) count += bench_progress()->rows[place].accepted;
    return count;
}

static void crowd_declared(ctest_t *test, uint8_t answer) {
    CHECK(test, declare_bench_open(BENCH_CROWD, bench_own()));
    declare_bench_reword(0);
    fixture_answer(answer);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), BENCH_CROWD_ROWS);
}

static void changed_rows_settle(ctest_t *test, uint32_t changed) {
    crowd_declared(test, FIXTURE_ACCEPTS);
    declare_bench_reword(changed);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), changed);
    for (uint32_t nth = 0; nth < changed; nth++) CHECK(test, bench_row_matches(nth, DECLARE_ACTION, (uint16_t)nth));
    CHECK_EQ_U64(test, accepted_rows(), BENCH_CROWD_ROWS);
    CHECK_EQ_U64(test, bench_waiting(), 0);
    CHECK_EQ_I64(test, declare_bench_start(3), EVTEST_OK);
    CHECK_EQ_U64(test, declare_bench_outputs(), 0);
}

static void t_every_number_of_changed_rows_settles_in_the_start(ctest_t *test) {
    const uint32_t numbers[] = {0, 1, 8, 9, 17, 193, BENCH_CROWD_ACTIONS};
    for (uint32_t pick = 0; pick < sizeof numbers / sizeof numbers[0]; pick++) changed_rows_settle(test, numbers[pick]);
}

static void t_a_refused_row_stops_no_other_and_waits_for_the_next_start(ctest_t *test) {
    crowd_declared(test, FIXTURE_ACCEPTS);
    declare_bench_reword(BENCH_CROWD_ACTIONS);
    fixture_answer(FIXTURE_ONE_REFUSED);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), BENCH_CROWD_ACTIONS);
    CHECK_EQ_U64(test, accepted_rows(), BENCH_CROWD_ROWS - 1u);
    CHECK_EQ_U64(test, bench_waiting(), 0);
    CHECK(test, bench_silent(LONG_TICKS));
    CHECK_EQ_I64(test, declare_bench_start(3), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_ACTION, FIXTURE_REFUSED_ROW));
    CHECK(test, bench_silent(LONG_TICKS));
}

static void t_a_refused_step_of_the_start_loses_its_rows_until_the_next_tick(ctest_t *test) {
    crowd_declared(test, FIXTURE_ACCEPTS);
    declare_bench_reword(BENCH_CROWD_ACTIONS);
    mod_declare_bench_refuse(true);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_REFUSED);
    CHECK_EQ_U64(test, accepted_rows(), BENCH_CROWD_ROWS);
    mod_declare_bench_refuse(false);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), BENCH_CROWD_ACTIONS);
    CHECK_EQ_U64(test, accepted_rows(), BENCH_CROWD_ROWS);
}

CTEST_SUITE("declare_start",
            {"every_number_of_changed_rows_settles_in_the_start", t_every_number_of_changed_rows_settles_in_the_start},
            {"a_refused_row_stops_no_other_and_waits_for_the_next_start",
             t_a_refused_row_stops_no_other_and_waits_for_the_next_start},
            {"a_refused_step_of_the_start_loses_its_rows_until_the_next_tick",
             t_a_refused_step_of_the_start_loses_its_rows_until_the_next_tick})
