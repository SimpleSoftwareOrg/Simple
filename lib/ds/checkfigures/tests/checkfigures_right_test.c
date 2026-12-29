#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/tests/checkfigures_kit.h"
#include "lib/ds/checkrule/checkrule.h"

enum { ROWS = 8, FRESH = 50, LOOK_DAY = 200, OTHERS = 7, WAIT_MS = 2000, CHANCE = 5000 };

static checkfigures_totals begin(void) {
    checkfigures_totals month = checkfigures_kit_month();
    (void)checkfigures_kit_begin(ROWS);
    (void)checkfigures_kit_put(&month);
    checkfigures_kit_remember();
    return month;
}

static void refused(ctest_t *test, const checkfigures_totals *totals, checkfigures_rc wanted) {
    CHECK_EQ_U64(test, checkfigures_kit_put(totals), wanted);
    CHECK(test, checkfigures_kit_unchanged());
}

static void t_fewer_runs_are_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.runs--;
    refused(test, &month, CHECKFIGURES_SMALLER);
}

static void t_a_smaller_wait_is_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.wait_ms--;
    refused(test, &month, CHECKFIGURES_SMALLER);
}

static void t_a_smaller_processor_time_is_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.processor_ms--;
    refused(test, &month, CHECKFIGURES_SMALLER);
}

static void t_fewer_known_waits_are_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.wait_timed--;
    refused(test, &month, CHECKFIGURES_SMALLER);
}

static void t_fewer_known_processor_times_are_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.cpu_timed--;
    refused(test, &month, CHECKFIGURES_SMALLER);
}

static void t_a_red_may_change_its_end(ctest_t *test) {
    checkfigures_totals month = begin();
    month.runs++;
    month.catches++;
    month.false_alarms--;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().runs, 401);
    CHECK_EQ_U64(test, checkfigures_kit_look().catches, 31);
    CHECK_EQ_U64(test, checkfigures_kit_look().false_alarms, 19);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 0);
}

static void t_all_other_figures_may_fall(ctest_t *test) {
    static checkfigures_totals fallen[OTHERS];
    for (uint32_t index = 0; index < OTHERS; index++) fallen[index] = checkfigures_kit_month();
    fallen[0].reds--;
    fallen[1].catches--;
    fallen[2].false_alarms--;
    fallen[3].unsteady--;
    fallen[4].left_out--;
    fallen[5].first_day--;
    fallen[6].last_day--;
    for (uint32_t index = 0; index < OTHERS; index++) {
        begin();
        CHECK_EQ_U64(test, checkfigures_kit_put(&fallen[index]), CHECKFIGURES_APPLIED);
        checkfigures_kit_remember();
        refused(test, &fallen[index], CHECKFIGURES_REPEATED);
    }
}

static void t_a_higher_series_may_be_smaller(ctest_t *test) {
    checkfigures_totals month = begin();
    checkfigures_totals fewer = {.check = month.check, .version = month.version, .corner = month.corner, .runs = FRESH, .series = month.series + 1u};
    checkfigures_row row;
    (void)checkfigures_kit_miss();
    CHECK_EQ_U64(test, checkfigures_kit_put(&fewer), CHECKFIGURES_APPLIED);
    row = checkfigures_kit_look();
    CHECK_EQ_U64(test, row.series, fewer.series);
    CHECK_EQ_U64(test, row.runs, FRESH);
    CHECK_EQ_U64(test, row.back_runs, FRESH);
    CHECK_EQ_U64(test, row.misses, 1);
    CHECK_EQ_U64(test, row.wait_ms + row.processor_ms + row.wait_timed + row.cpu_timed, 0);
    checkfigures_kit_remember();
    refused(test, &fewer, CHECKFIGURES_REPEATED);
    fewer.runs--;
    refused(test, &fewer, CHECKFIGURES_SMALLER);
}

static void t_a_higher_series_counts_from_its_first_totals(ctest_t *test) {
    checkfigures_totals month = begin();
    month.series = UINT32_MAX;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 400);
    month.runs += FRESH;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 400);
}

static void t_a_lower_series_is_refused(ctest_t *test) {
    checkfigures_totals month = begin();
    month.series--;
    refused(test, &month, CHECKFIGURES_OLD_SERIES);
    month.runs++;
    refused(test, &month, CHECKFIGURES_OLD_SERIES);
    month.version++;
    refused(test, &month, CHECKFIGURES_OLD_SERIES);
}

static checkrule_answer ask(void) {
    static const checkrule_facts facts = {.state = CHECKRULE_ALWAYS, .group = CHECKRULE_NO_GROUP, .stage = CHECKRULE_SWITCH, .today = LOOK_DAY};
    checkfigures_row row = checkfigures_kit_look();
    checkrule_limits limits = checkrule_usual();
    checkrule_figures figures = {.wait_ms = row.wait_ms,
                                 .runs = row.runs,
                                 .wait_timed = row.wait_timed,
                                 .back_runs = row.back_runs,
                                 .first_day = row.first_day,
                                 .chance = CHANCE};
    return checkrule_next(&figures, &facts, &limits);
}

static void put_runs(checkfigures_totals *totals, uint32_t runs) {
    totals->runs = runs;
    totals->wait_timed = runs;
    totals->wait_ms = (uint64_t)runs * WAIT_MS;
    (void)checkfigures_kit_put(totals);
}

static void needs_300_new_runs(ctest_t *test, checkfigures_totals *totals) {
    put_runs(totals, 400);
    CHECK_EQ_U64(test, ask().reason, CHECKRULE_FEW_RUNS);
    put_runs(totals, 699);
    CHECK_EQ_U64(test, ask().reason, CHECKRULE_FEW_RUNS);
    put_runs(totals, 700);
    CHECK_EQ_U64(test, ask().state, CHECKRULE_DRAWN);
}

static void t_runs_of_an_old_version_that_comes_back_do_not_count(ctest_t *test) {
    checkfigures_totals first = checkfigures_kit_month();
    checkfigures_totals second = first;
    second.version++;
    (void)checkfigures_kit_begin(ROWS);
    put_runs(&first, 400);
    CHECK_EQ_U64(test, ask().state, CHECKRULE_DRAWN);
    put_runs(&second, FRESH);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, FRESH);
    needs_300_new_runs(test, &first);
}

static void t_runs_before_a_higher_series_do_not_count(ctest_t *test) {
    checkfigures_totals totals = checkfigures_kit_month();
    (void)checkfigures_kit_begin(ROWS);
    put_runs(&totals, 1000);
    totals.series++;
    needs_300_new_runs(test, &totals);
}

CTEST_SUITE("checkfigures_right",
            {"fewer_runs_are_refused", t_fewer_runs_are_refused},
            {"a_smaller_wait_is_refused", t_a_smaller_wait_is_refused},
            {"a_smaller_processor_time_is_refused", t_a_smaller_processor_time_is_refused},
            {"fewer_known_waits_are_refused", t_fewer_known_waits_are_refused},
            {"fewer_known_processor_times_are_refused", t_fewer_known_processor_times_are_refused},
            {"a_red_may_change_its_end", t_a_red_may_change_its_end},
            {"all_other_figures_may_fall", t_all_other_figures_may_fall},
            {"a_higher_series_may_be_smaller", t_a_higher_series_may_be_smaller},
            {"a_higher_series_counts_from_its_first_totals", t_a_higher_series_counts_from_its_first_totals},
            {"a_lower_series_is_refused", t_a_lower_series_is_refused},
            {"runs_of_an_old_version_that_comes_back_do_not_count", t_runs_of_an_old_version_that_comes_back_do_not_count},
            {"runs_before_a_higher_series_do_not_count", t_runs_before_a_higher_series_do_not_count})
