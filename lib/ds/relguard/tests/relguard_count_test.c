#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/tests/relguard_kit.h"

enum { ENOUGH = 200, MANY = 1000, CASES = 5, CLEAR = 17 };

static const relguard_limit g_payment = {.name = "payment", .factor = 120, .least_total = 300};

static relguard *guard_for(relguard_limit limit) {
    relguard *guard = relguard_kit_guard();
    return relguard_step(guard, &limit, 1) ? guard : NULL;
}

static relguard_answer errors(relguard *guard, relguard_sum before, relguard_sum now) {
    return relguard_kit_count(guard, "errors", before, now);
}

static void t_twice_the_rate_stops(ctest_t *test) {
    relguard_answer answer;
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){50, MANY}, (relguard_sum){99, MANY}));
    answer = errors(relguard_kit_guard(), (relguard_sum){50, MANY}, (relguard_sum){100, MANY});
    relguard_kit_stopped(test, answer, RELGUARD_WORSE, (relguard_kit_edge){100, 100});
    CHECK_EQ_STR(test, answer.name, "errors");
}

static void t_the_sides_may_have_different_totals(ctest_t *test) {
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){451, 9 * MANY}, (relguard_sum){100, MANY}));
    relguard_kit_stopped(test, errors(relguard_kit_guard(), (relguard_sum){451, 9 * MANY}, (relguard_sum){101, MANY}), RELGUARD_WORSE,
                         (relguard_kit_edge){101, 101});
    relguard_kit_stopped(test, errors(relguard_kit_guard(), (relguard_sum){450, 9 * MANY}, (relguard_sum){100, MANY}), RELGUARD_WORSE,
                         (relguard_kit_edge){100, 100});
}

static void t_a_hair_under_twice_the_rate_goes_on(ctest_t *test) {
    relguard_sum before = {500, 20 * MANY - 1};
    relguard_kit_quiet(test, errors(relguard_kit_guard(), before, (relguard_sum){50, MANY}));
    relguard_kit_stopped(test, errors(relguard_kit_guard(), before, (relguard_sum){51, MANY}), RELGUARD_WORSE,
                         (relguard_kit_edge){51, 51});
}

static void t_4_cases_never_stop(ctest_t *test) {
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){0, MANY}, (relguard_sum){CASES - 1, ENOUGH}));
    relguard_kit_stopped(test, errors(relguard_kit_guard(), (relguard_sum){0, MANY}, (relguard_sum){CASES, ENOUGH}), RELGUARD_WORSE,
                         (relguard_kit_edge){CASES, CASES});
}

static void t_199_answers_never_stop(ctest_t *test) {
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){0, ENOUGH - 1}, (relguard_sum){ENOUGH, ENOUGH}));
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){0, ENOUGH}, (relguard_sum){ENOUGH - 1, ENOUGH - 1}));
    relguard_kit_quiet(test, errors(relguard_kit_guard(), (relguard_sum){0, 0}, (relguard_sum){MANY, MANY}));
    relguard_kit_stopped(test, errors(relguard_kit_guard(), (relguard_sum){0, ENOUGH}, (relguard_sum){ENOUGH, ENOUGH}),
                         RELGUARD_WORSE, (relguard_kit_edge){ENOUGH, CLEAR});
}

static void t_rows_add_up(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    for (uint32_t row = 0; row < 4; row++) relguard_kit_quiet(test, errors(guard, (relguard_sum){0, 50}, (relguard_sum){4, 50}));
    relguard_kit_stopped(test, errors(guard, (relguard_sum){0, 0}, (relguard_sum){1, 1}), RELGUARD_WORSE,
                         (relguard_kit_edge){CLEAR, CLEAR});
}

static void t_a_row_of_the_old_version_alone_can_stop(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_row before = {.name = "errors", .side = RELGUARD_OLD, .total = ENOUGH};
    relguard_kit_quiet(test, errors(guard, (relguard_sum){0, 0}, (relguard_sum){CLEAR, ENOUGH}));
    relguard_kit_stopped(test, relguard_count(guard, &before, KIT_START_NS), RELGUARD_WORSE, (relguard_kit_edge){CLEAR, CLEAR});
}

static void t_figures_are_apart(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){0, ENOUGH}, (relguard_sum){CLEAR - 1, ENOUGH}));
    relguard_kit_quiet(test, relguard_kit_count(guard, "taps", (relguard_sum){0, ENOUGH}, (relguard_sum){CLEAR - 1, ENOUGH}));
    relguard_kit_quiet(test, relguard_kit_count(guard, "error", (relguard_sum){0, ENOUGH}, (relguard_sum){CLEAR - 1, ENOUGH}));
    CHECK_EQ_STR(test, relguard_kit_count(guard, "taps", (relguard_sum){0, 0}, (relguard_sum){1, 1}).name, "taps");
}

static void t_a_named_figure_has_its_own_limit(ctest_t *test) {
    relguard_sum before = {MANY, 10 * MANY};
    relguard_kit_quiet(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){1200, 10 * MANY}));
    relguard_kit_stopped(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){1201, 10 * MANY}),
                         RELGUARD_WORSE, (relguard_kit_edge){1201, 1201});
    relguard_kit_quiet(test, relguard_kit_count(guard_for(g_payment), "errors", before, (relguard_sum){199, MANY}));
    relguard_kit_stopped(test, relguard_kit_count(guard_for(g_payment), "errors", before, (relguard_sum){200, MANY}),
                         RELGUARD_WORSE, (relguard_kit_edge){200, 200});
}

static void t_a_named_figure_has_its_own_least_number(ctest_t *test) {
    relguard_sum before = {0, 2 * MANY};
    relguard_kit_quiet(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){299, 299}));
    relguard_kit_stopped(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){300, 300}),
                         RELGUARD_WORSE, (relguard_kit_edge){300, CASES});
    relguard_kit_quiet(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){4, 300}));
    relguard_kit_stopped(test, relguard_kit_count(guard_for(g_payment), "payment", before, (relguard_sum){5, 300}),
                         RELGUARD_WORSE, (relguard_kit_edge){CASES, CASES});
}

static void t_a_named_figure_may_be_looser_too(ctest_t *test) {
    relguard_limit loose = {.name = "payment", .factor = 1600, .least_total = 0};
    relguard_sum before = {2, 100};
    relguard_kit_quiet(test, relguard_kit_count(guard_for(loose), "payment", before, (relguard_sum){32, 100}));
    relguard_kit_stopped(test, relguard_kit_count(guard_for(loose), "payment", before, (relguard_sum){33, 100}), RELGUARD_WORSE,
                         (relguard_kit_edge){33, 33});
    relguard_kit_quiet(test, relguard_kit_count(guard_for(loose), "payment", (relguard_sum){0, 0}, (relguard_sum){100, 100}));
}

static void t_too_few_cases_are_not_counted_yet(ctest_t *test) {
    relguard *guard = guard_for(g_payment);
    CHECK(test, !relguard_counted(guard, "payment"));
    CHECK(test, !relguard_counted(guard, "errors"));
    (void)relguard_kit_count(guard, "payment", (relguard_sum){0, 299}, (relguard_sum){0, 300});
    CHECK(test, !relguard_counted(guard, "payment"));
    (void)relguard_kit_count(guard, "payment", (relguard_sum){0, 1}, (relguard_sum){0, 0});
    CHECK(test, relguard_counted(guard, "payment"));
    (void)errors(guard, (relguard_sum){0, ENOUGH}, (relguard_sum){0, ENOUGH - 1});
    CHECK(test, !relguard_counted(guard, "errors"));
    (void)errors(guard, (relguard_sum){0, 0}, (relguard_sum){0, 1});
    CHECK(test, relguard_counted(guard, "errors"));
}

static void t_a_new_step_counts_anew(ctest_t *test) {
    relguard *guard = guard_for(g_payment);
    relguard_kit_quiet(test, errors(guard, (relguard_sum){0, ENOUGH}, (relguard_sum){CLEAR - 1, ENOUGH}));
    CHECK(test, relguard_step(guard, NULL, 0));
    CHECK(test, !relguard_counted(guard, "errors"));
    relguard_kit_quiet(test, errors(guard, (relguard_sum){0, ENOUGH}, (relguard_sum){CLEAR - 1, ENOUGH}));
    relguard_kit_quiet(test, relguard_kit_count(guard, "payment", (relguard_sum){100, MANY}, (relguard_sum){199, MANY}));
}

static void t_a_step_with_a_broken_row_changes_nothing(ctest_t *test) {
    relguard_limit limits[RELGUARD_NAMED + 1] = {
        {.name = "one"}, {.name = "two"}, {.name = "three"}, {.name = "four"}, {.name = "five"}};
    relguard *guard = relguard_kit_guard();
    (void)errors(guard, (relguard_sum){0, ENOUGH}, (relguard_sum){0, ENOUGH});
    CHECK(test, !relguard_step(guard, limits, RELGUARD_NAMED + 1));
    limits[3] = limits[1];
    CHECK(test, !relguard_step(guard, limits, RELGUARD_NAMED));
    limits[3].name[0] = 0;
    CHECK(test, !relguard_step(guard, limits, RELGUARD_NAMED));
    CHECK(test, relguard_counted(guard, "errors"));
    limits[3] = limits[4];
    CHECK(test, relguard_step(guard, limits, RELGUARD_NAMED));
}

static void t_a_name_may_fill_all_32_bytes(ctest_t *test) {
    relguard_row row = {.side = RELGUARD_NEW, .total = ENOUGH};
    relguard *guard = relguard_kit_guard();
    relguard_answer answer;
    memset(row.name, 'a', sizeof row.name);
    relguard_kit_quiet(test, relguard_count(guard, &row, KIT_START_NS));
    row.name[RELGUARD_NAME - 1] = 'b';
    row.cases = CLEAR;
    relguard_kit_quiet(test, relguard_count(guard, &row, KIT_START_NS));
    row.side = RELGUARD_OLD;
    row.cases = 0;
    answer = relguard_count(guard, &row, KIT_START_NS);
    relguard_kit_stopped(test, answer, RELGUARD_WORSE, (relguard_kit_edge){CLEAR, CLEAR});
    CHECK_EQ_MEM(test, answer.name, sizeof answer.name, row.name, sizeof row.name);
}

static void t_the_largest_numbers_are_exact(ctest_t *test) {
    relguard_sum before = {UINT32_MAX / 2, UINT32_MAX};
    relguard_kit_quiet(test, errors(relguard_kit_guard(), before, (relguard_sum){UINT32_MAX - 2, UINT32_MAX}));
    relguard_kit_stopped(test, errors(relguard_kit_guard(), before, (relguard_sum){UINT32_MAX - 1, UINT32_MAX}), RELGUARD_WORSE,
                         (relguard_kit_edge){UINT32_MAX - 1, UINT32_MAX - 1});
}

CTEST_SUITE("relguard_count",
            {"twice_the_rate_stops", t_twice_the_rate_stops},
            {"the_sides_may_have_different_totals", t_the_sides_may_have_different_totals},
            {"a_hair_under_twice_the_rate_goes_on", t_a_hair_under_twice_the_rate_goes_on},
            {"4_cases_never_stop", t_4_cases_never_stop},
            {"199_answers_never_stop", t_199_answers_never_stop},
            {"rows_add_up", t_rows_add_up},
            {"a_row_of_the_old_version_alone_can_stop", t_a_row_of_the_old_version_alone_can_stop},
            {"figures_are_apart", t_figures_are_apart},
            {"a_named_figure_has_its_own_limit", t_a_named_figure_has_its_own_limit},
            {"a_named_figure_has_its_own_least_number", t_a_named_figure_has_its_own_least_number},
            {"a_named_figure_may_be_looser_too", t_a_named_figure_may_be_looser_too},
            {"too_few_cases_are_not_counted_yet", t_too_few_cases_are_not_counted_yet},
            {"a_new_step_counts_anew", t_a_new_step_counts_anew},
            {"a_step_with_a_broken_row_changes_nothing", t_a_step_with_a_broken_row_changes_nothing},
            {"a_name_may_fill_all_32_bytes", t_a_name_may_fill_all_32_bytes},
            {"the_largest_numbers_are_exact", t_the_largest_numbers_are_exact})
