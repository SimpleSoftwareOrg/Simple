#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/steporder/tests/steporder_kit.h"

static const steporder_rule g_one_place = {.places = 1};
static const steporder_kit_row g_race[] = {
    {.expected_ms = 9, .changed = true},
    {.changed = true, .before_count = 1, .befores = {0}},
    {.expected_ms = 5, .changed = true},
    {.expected_ms = 4, .changed = true},
};

static void check_counts(ctest_t *test, const steporder *order, steporder_counts counts) {
    CHECK_EQ_U64(test, order->counts.ran, counts.ran);
    CHECK_EQ_U64(test, order->counts.stored, counts.stored);
    CHECK_EQ_U64(test, order->counts.not_run, counts.not_run);
    CHECK_EQ_U64(test, order->counts.red, counts.red);
}

static void t_a_failed_step_does_not_stop_the_others(ctest_t *test) {
    static const steporder_kit_row rows[] = {
        {.changed = true},
        {.changed = true, .before_count = 1, .befores = {0}},
        {.changed = true, .before_count = 1, .befores = {1}},
        {.changed = true, .before_count = 2, .befores = {0, 4}},
        {.changed = true},
        {.changed = true, .before_count = 1, .befores = {4}},
    };
    steporder order;
    (void)steporder_kit_begin(&order, rows, 6, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "rooooo"), "045");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "XNNNRR");
    check_counts(test, &order, (steporder_counts){.ran = 2, .not_run = 3, .red = 1});
}

typedef struct played {
    const char *given;
    const char *states;
    steporder_counts counts;
} played;

static void play_saving(ctest_t *test, const char *ends, const played *expected) {
    static const steporder_kit_row rows[] = {
        {.changed = true, .earlier = 1},
        {.earlier = 1, .before_count = 1, .befores = {0}},
        {.earlier = 1, .before_count = 1, .befores = {1}},
        {.changed = true, .earlier = 1},
        {.earlier = 1, .before_count = 2, .befores = {0, 3}},
    };
    steporder order;
    (void)steporder_kit_begin(&order, rows, 5, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, ends), expected->given);
    CHECK_EQ_STR(test, steporder_kit_states(&order), expected->states);
    check_counts(test, &order, expected->counts);
}

static void t_the_same_output_saves_the_rest(ctest_t *test) {
    play_saving(test, "soooo", &(played){"034", "RSSRR", {.ran = 3, .stored = 2}});
    play_saving(test, "sooso", &(played){"03", "RSSRS", {.ran = 2, .stored = 3}});
    play_saving(test, "gooff", &(played){"034", "FSSFF", {.stored = 5}});
    play_saving(test, "ossss", &(played){"0134", "RRSRR", {.ran = 4, .stored = 1}});
}

static void t_nothing_changed_nothing_runs(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.earlier = 1, .before_count = 1, .befores = {1}}, {.earlier = 1}};
    steporder order;
    uint32_t step;
    (void)steporder_kit_begin(&order, rows, 2, &g_one_place);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_OVER);
    CHECK_EQ_STR(test, steporder_kit_states(&order), "SS");
    check_counts(test, &order, (steporder_counts){.stored = 2});
}

static void t_without_an_earlier_result_it_runs(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.earlier = 0}, {.earlier = 1, .before_count = 1, .befores = {0}}};
    steporder order;
    uint32_t step = 9;
    (void)steporder_kit_begin(&order, rows, 2, &g_one_place);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 0);
    CHECK(test, steporder_kit_end(&order, 0, STEPORDER_RAN, 0));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, step, 1);
    CHECK(test, steporder_kit_end(&order, 1, STEPORDER_RAN, 1));
    CHECK_EQ_STR(test, steporder_kit_states(&order), "RR");
}

static void t_a_dropped_step_is_not_red(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true}, {.changed = true, .before_count = 1, .befores = {0}}, {.changed = true}};
    steporder order;
    (void)steporder_kit_begin(&order, rows, 3, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "doo"), "02");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "NNR");
    check_counts(test, &order, (steporder_counts){.ran = 1, .not_run = 2});
}

static void t_it_stops_at_the_first_red(ctest_t *test) {
    static const steporder_rule stopping = {.places = 1, .stop_at_red = true};
    steporder order;
    (void)steporder_kit_begin(&order, g_race, 4, &stopping);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "rooo"), "0");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "XNNN");
    check_counts(test, &order, (steporder_counts){.not_run = 3, .red = 1});
    (void)steporder_kit_begin(&order, g_race, 4, &g_one_place);
    CHECK_EQ_STR(test, steporder_kit_play(&order, "rooo"), "023");
    CHECK_EQ_STR(test, steporder_kit_states(&order), "XNRR");
    check_counts(test, &order, (steporder_counts){.ran = 2, .not_run = 1, .red = 1});
}

static void t_what_runs_at_a_stop_ends_by_itself(ctest_t *test) {
    static const steporder_rule two_places = {.places = 2};
    steporder order;
    uint32_t step;
    (void)steporder_kit_begin(&order, g_race, 4, &two_places);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    steporder_stop(&order);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_WAIT);
    CHECK_EQ_STR(test, steporder_kit_states(&order), "gNgN");
    CHECK(test, steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_WAIT);
    CHECK(test, steporder_dropped(&order, 2));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_OVER);
    CHECK_EQ_STR(test, steporder_kit_states(&order), "RNNN");
    check_counts(test, &order, (steporder_counts){.ran = 1, .not_run = 3});
}

static void t_a_word_counts_once(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true}, {.changed = true, .before_count = 1, .befores = {0}}};
    steporder order;
    uint32_t step;
    (void)steporder_kit_begin(&order, rows, 2, &g_one_place);
    CHECK(test, !steporder_kit_end(&order, 1, STEPORDER_RAN, 9));
    CHECK(test, !steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK(test, steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK(test, !steporder_kit_end(&order, 0, STEPORDER_RAN, 9));
    CHECK(test, !steporder_found(&order, 0, NULL));
    CHECK(test, !steporder_dropped(&order, 0));
    order.memory.rows[2].state = STEPORDER_GIVEN;
    CHECK(test, !steporder_failed(&order, 2));
    CHECK(test, !steporder_failed(&order, STEPORDER_STEPS));
    CHECK_EQ_U64(test, order.given, 0);
    CHECK_EQ_STR(test, steporder_kit_states(&order), "Ry");
    check_counts(test, &order, (steporder_counts){.ran = 1});
}

static void t_every_byte_of_a_digest_counts(ctest_t *test) {
    static const steporder_kit_row rows[] = {{.changed = true, .earlier = 1}, {.earlier = 1, .before_count = 1, .befores = {0}}};
    steporder_digest other = {{1}};
    steporder order;
    uint32_t step;
    other.bytes[STEPORDER_DIGEST_BYTES - 1] = 1;
    (void)steporder_kit_begin(&order, rows, 2, &g_one_place);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK(test, steporder_ended(&order, 0, &other));
    CHECK_EQ_STR(test, steporder_kit_states(&order), "Ry");
}

static void t_a_digest_may_begin_with_zeros(ctest_t *test) {
    static const uint32_t befores[] = {0};
    steporder_step steps[] = {{.changed = true}, {.before_count = 1}};
    steporder_row rows[2];
    uint32_t afters[1];
    uint32_t heap[2];
    uint32_t work[2];
    steporder order;
    uint32_t step;
    steps[0].earlier.bytes[STEPORDER_DIGEST_BYTES - 1] = 1;
    steps[1].earlier = steps[0].earlier;
    (void)steporder_begin(&order, &(steporder_graph){steps, befores, 2, 1}, &(steporder_memory){rows, afters, heap, work, 1}, &g_one_place);
    CHECK_EQ_U64(test, steporder_next(&order, &step), STEPORDER_RUN);
    CHECK(test, steporder_ended(&order, 0, &steps[0].earlier));
    CHECK_EQ_STR(test, steporder_kit_states(&order), "RS");
}

CTEST_SUITE("steporder_end", {"a_failed_step_does_not_stop_the_others", t_a_failed_step_does_not_stop_the_others},
            {"the_same_output_saves_the_rest", t_the_same_output_saves_the_rest},
            {"nothing_changed_nothing_runs", t_nothing_changed_nothing_runs},
            {"without_an_earlier_result_it_runs", t_without_an_earlier_result_it_runs},
            {"a_dropped_step_is_not_red", t_a_dropped_step_is_not_red}, {"it_stops_at_the_first_red", t_it_stops_at_the_first_red},
            {"what_runs_at_a_stop_ends_by_itself", t_what_runs_at_a_stop_ends_by_itself}, {"a_word_counts_once", t_a_word_counts_once},
            {"every_byte_of_a_digest_counts", t_every_byte_of_a_digest_counts},
            {"a_digest_may_begin_with_zeros", t_a_digest_may_begin_with_zeros})
