#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/tests/relguard_kit.h"

enum { ENOUGH = 200, MANY = 1000 };

static const uint32_t MOST = UINT32_C(1) << 31;

static relguard_answer errors(relguard_sum before, relguard_sum now) {
    return relguard_kit_count(relguard_kit_guard(), "errors", before, now);
}

static void stops_only_from(ctest_t *test, relguard_sum before, relguard_sum now) {
    relguard_sum one_below = {now.cases - 1, now.total};
    relguard_kit_quiet(test, errors(before, one_below));
    relguard_kit_stopped(test, errors(before, now), RELGUARD_WORSE, (relguard_kit_edge){now.cases, now.cases});
}

static void t_what_chance_explains_never_stops(ctest_t *test) {
    stops_only_from(test, (relguard_sum){0, ENOUGH}, (relguard_sum){17, ENOUGH});
    stops_only_from(test, (relguard_sum){30, MANY}, (relguard_sum){71, MANY});
}

static void t_the_share_of_the_answers_counts(ctest_t *test) {
    stops_only_from(test, (relguard_sum){0, ENOUGH}, (relguard_sum){145, 9 * ENOUGH});
    stops_only_from(test, (relguard_sum){8, 9 * ENOUGH}, (relguard_sum){6, ENOUGH});
}

static void t_a_named_figure_is_no_exception(ctest_t *test) {
    relguard_limit limit = {.name = "payment", .factor = 120, .least_total = 300};
    relguard_sum before = {30, MANY};
    relguard *guard = relguard_kit_guard();
    CHECK(test, relguard_step(guard, &limit, 1));
    relguard_kit_quiet(test, relguard_kit_count(guard, "payment", before, (relguard_sum){70, MANY}));
    CHECK(test, relguard_step(guard, &limit, 1));
    relguard_kit_stopped(test, relguard_kit_count(guard, "payment", before, (relguard_sum){71, MANY}), RELGUARD_WORSE,
                         (relguard_kit_edge){71, 71});
}

static void t_a_better_version_never_stops(ctest_t *test) {
    relguard_limit limit = {.name = "payment", .factor = 50, .least_total = 300};
    relguard *guard = relguard_kit_guard();
    CHECK(test, relguard_step(guard, &limit, 1));
    relguard_kit_quiet(test, relguard_kit_count(guard, "payment", (relguard_sum){300, MANY}, (relguard_sum){160, MANY}));
}

static relguard_fact fact_of(relguard *guard, relguard_sum before, relguard_sum now) {
    relguard_kit_count(guard, "errors", before, now);
    return relguard_judged(guard).fact;
}

static void t_what_chance_explains_holds_nothing_back(ctest_t *test) {
    relguard_sum before = {35, MANY};
    CHECK_EQ_U64(test, fact_of(relguard_kit_guard(), before, (relguard_sum){65, MANY}), RELGUARD_NOT_WORSE);
    CHECK_EQ_U64(test, fact_of(relguard_kit_guard(), before, (relguard_sum){66, MANY}), RELGUARD_GOT_WORSE);
}

static void t_both_distances_are_configuration(ctest_t *test) {
    relguard_rule rule = relguard_usual();
    relguard_sum before = {0, ENOUGH};
    rule.worse_apart = 10;
    rule.judged_apart = 7;
    CHECK_EQ_U64(test, fact_of(relguard_kit_guard_with(&rule), before, (relguard_sum){7, ENOUGH}), RELGUARD_NOT_WORSE);
    CHECK_EQ_U64(test, fact_of(relguard_kit_guard_with(&rule), before, (relguard_sum){8, ENOUGH}), RELGUARD_GOT_WORSE);
    relguard_kit_quiet(test, relguard_kit_count(relguard_kit_guard_with(&rule), "errors", before, (relguard_sum){10, ENOUGH}));
    relguard_kit_stopped(test, relguard_kit_count(relguard_kit_guard_with(&rule), "errors", before, (relguard_sum){11, ENOUGH}),
                         RELGUARD_WORSE, (relguard_kit_edge){11, 11});
}

static void t_above_2_to_the_31_all_numbers_are_halved(ctest_t *test) {
    stops_only_from(test, (relguard_sum){0, MOST}, (relguard_sum){17, MOST});
    stops_only_from(test, (relguard_sum){0, MOST + 1}, (relguard_sum){34, MOST});
    stops_only_from(test, (relguard_sum){0, MOST}, (relguard_sum){34, MOST + 1});
    stops_only_from(test, (relguard_sum){61, MOST + 1}, (relguard_sum){142, MOST + 1});
}

static void t_the_largest_distance_does_not_overflow(ctest_t *test) {
    relguard_rule rule = relguard_usual();
    relguard_sum none = {0, UINT32_MAX};
    relguard_sum all = {UINT32_MAX, UINT32_MAX};
    rule.worse_apart = UINT32_MAX;
    relguard_kit_quiet(test, relguard_kit_count(relguard_kit_guard_with(&rule), "errors", none, all));
    rule.worse_apart = MOST - 2;
    relguard_kit_stopped(test, relguard_kit_count(relguard_kit_guard_with(&rule), "errors", none, all), RELGUARD_WORSE,
                         (relguard_kit_edge){UINT32_MAX, UINT32_MAX - 1});
}

CTEST_SUITE("relguard_chance",
            {"what_chance_explains_never_stops", t_what_chance_explains_never_stops},
            {"the_share_of_the_answers_counts", t_the_share_of_the_answers_counts},
            {"a_named_figure_is_no_exception", t_a_named_figure_is_no_exception},
            {"a_better_version_never_stops", t_a_better_version_never_stops},
            {"what_chance_explains_holds_nothing_back", t_what_chance_explains_holds_nothing_back},
            {"both_distances_are_configuration", t_both_distances_are_configuration},
            {"above_2_to_the_31_all_numbers_are_halved", t_above_2_to_the_31_all_numbers_are_halved},
            {"the_largest_distance_does_not_overflow", t_the_largest_distance_does_not_overflow})
