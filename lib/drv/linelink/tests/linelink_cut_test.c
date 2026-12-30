#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/tests/kit.h"

enum { LINES = 4, TEXT = 40, STEPS_MOST = 300, PLACES_TO_CUT = 90, CONNECTION = 2 };

typedef enum { CUT_LINE = 0, CUT_MAIN, CUT_BOTH, CUT_FORMS } cut_form;

static kit_helper helper;

static bool cut_now(cut_form form) {
    if (form == CUT_LINE) {
        linelink_helper_cut(&helper);
        return true;
    }
    linelink_kit_crash();
    if (form == CUT_BOTH) linelink_helper_cut(&helper);
    return linelink_kit_start();
}

static bool small_step(uint32_t step) {
    simclock_advance(&linelink_kit.clock, 5);
    if (step % 3u == 0) linelink_helper_step(&helper);
    if (step % 3u == 1) linelink_kit_link_only();
    return step % 3u != 2 || linelink_kit_host_only();
}

static bool finished(void) {
    const kit_log *log = linelink_kit_log();
    return log->came[CONNECTION] == LINES && log->taken[CONNECTION] == LINES && helper.got == LINES && helper.dropped == LINES;
}

static bool begin(void) {
    linelink_kit_reset();
    memset(&helper, 0, sizeof helper);
    helper.connection = CONNECTION;
    helper.made = LINES;
    helper.length = TEXT;
    if (!linelink_kit_start()) return false;
    for (uint64_t number = 1; number <= LINES; number++) {
        if (!linelink_kit_ask(CONNECTION, number, TEXT)) return false;
    }
    return true;
}

static uint32_t steps_with_a_cut(ctest_t *test, cut_form form, uint32_t place) {
    uint32_t step = 0;
    CHECK(test, begin());
    while (step < STEPS_MOST && (!finished() || step <= place)) {
        if (!small_step(step) || (step == place && !cut_now(form))) return STEPS_MOST;
        step++;
    }
    return step;
}

static void t_a_cut_at_every_line_loses_none_and_doubles_none(ctest_t *test) {
    for (uint32_t form = 0; form < CUT_FORMS; form++) {
        for (uint32_t place = 0; place < PLACES_TO_CUT; place++) {
            uint32_t steps = steps_with_a_cut(test, form, place);
            CHECK(test, steps < STEPS_MOST && finished());
            CHECK_EQ_U64(test, linelink_kit_log()->broken + linelink_kit_log()->garbled, 0);
            CHECK_EQ_U64(test, helper.faults, 0);
        }
    }
}

static void t_the_lines_fit_into_the_places_that_are_cut(ctest_t *test) {
    uint32_t step = 0;
    CHECK(test, begin());
    while (step < PLACES_TO_CUT && !finished()) {
        CHECK(test, small_step(step));
        step++;
    }
    CHECK(test, finished());
}

static void t_a_new_start_of_main_knows_the_lines_that_wait(ctest_t *test) {
    CHECK(test, begin());
    linelink_kit_crash();
    CHECK(test, linelink_kit_start());
    CHECK(test, linelink_kit_ask(CONNECTION, LINES + 1, TEXT));
    linelink_kit_crash();
    CHECK(test, linelink_kit_start());
    helper.made = 0;
    for (uint32_t step = 0; step < PLACES_TO_CUT; step++) CHECK(test, small_step(step));
    CHECK_EQ_U64(test, helper.got, LINES + 1);
    CHECK_EQ_U64(test, helper.faults, 0);
}

static void t_a_line_taken_and_not_printed_is_sent_again(ctest_t *test) {
    CHECK(test, begin());
    for (uint32_t step = 0; step < PLACES_TO_CUT; step++) CHECK(test, small_step(step));
    CHECK(test, finished());
    linelink_helper_cut(&helper);
    helper.got = LINES - 1;
    for (uint32_t step = 0; step < PLACES_TO_CUT; step++) CHECK(test, small_step(step));
    CHECK_EQ_U64(test, linelink_kit_log()->heard[CONNECTION], LINES - 1);
    CHECK(test, finished());
    CHECK_EQ_U64(test, linelink_kit_log()->broken + linelink_kit_log()->garbled + helper.faults, 0);
}

static void t_a_helper_without_memory_goes_on_with_the_numbers(ctest_t *test) {
    CHECK(test, begin());
    for (uint32_t step = 0; step < PLACES_TO_CUT; step++) CHECK(test, small_step(step));
    CHECK(test, finished());
    linelink_helper_cut(&helper);
    linelink_kit_crash();
    CHECK(test, linelink_kit_start());
    CHECK(test, linelink_kit_ask(CONNECTION, LINES + 1, TEXT));
    memset(&helper, 0, sizeof helper);
    helper.connection = CONNECTION;
    helper.made = LINES + 1;
    helper.length = TEXT;
    for (uint32_t step = 0; step < PLACES_TO_CUT; step++) CHECK(test, small_step(step));
    CHECK_EQ_U64(test, linelink_kit_log()->came[CONNECTION], LINES + 1);
    CHECK_EQ_U64(test, linelink_kit_log()->broken + linelink_kit_log()->garbled, 0);
    CHECK_EQ_U64(test, helper.got, LINES + 1);
    CHECK_EQ_U64(test, linelink_kit_log()->heard[CONNECTION], 0);
    CHECK_EQ_U64(test, helper.faults, 0);
}

CTEST_SUITE("linelink_cut",
            {"a_cut_at_every_line_loses_none_and_doubles_none", t_a_cut_at_every_line_loses_none_and_doubles_none},
            {"the_lines_fit_into_the_places_that_are_cut", t_the_lines_fit_into_the_places_that_are_cut},
            {"a_new_start_of_main_knows_the_lines_that_wait", t_a_new_start_of_main_knows_the_lines_that_wait},
            {"a_line_taken_and_not_printed_is_sent_again", t_a_line_taken_and_not_printed_is_sent_again},
            {"a_helper_without_memory_goes_on_with_the_numbers", t_a_helper_without_memory_goes_on_with_the_numbers})
