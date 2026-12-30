#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/costbook/tests/costbook_kit.h"

static void t_an_empty_book_gives_the_first_values(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    kit_answer answer;
    costbook_kit_begin(8);
    question.first = (demand){1, 2, 3, 4, 5, 6, 7, 8, 9};
    answer = costbook_kit_ask(&question);
    CHECK_EQ_MEM(test, &answer.value, sizeof answer.value, &question.first, sizeof question.first);
    for (uint32_t index = 0; index < COSTBOOK_ANSWERS; index++) CHECK_EQ_U64(test, answer.source.of[index], COSTBOOK_FROM_FIRST);
}

static void t_a_class_answers_for_a_new_kind(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    kit_answer answer;
    costbook_kit_begin(8);
    question.first = costbook_kit_run(5);
    (void)kit_add_used(KIT_KIND + 1, costbook_kit_run(700));
    answer = costbook_kit_ask(&question);
    CHECK_EQ_U64(test, answer.value.run_ms, 700);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_RUN], COSTBOOK_FROM_CLASS);
}

static void t_a_kind_answers_before_its_class(ctest_t *test) {
    kit_answer answer;
    costbook_kit_begin(8);
    (void)kit_add_used(KIT_KIND, costbook_kit_run(40));
    for (uint32_t index = 0; index < 5; index++) (void)kit_add_used(KIT_KIND + 1, costbook_kit_run(700));
    answer = costbook_kit_ask_kind(KIT_KIND);
    CHECK_EQ_U64(test, answer.value.run_ms, 40);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_RUN], COSTBOOK_FROM_KIND);
}

static void t_each_figure_takes_its_own_step(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    kit_answer answer;
    costbook_kit_begin(8);
    question.first = kit_nothing();
    question.first.network_kib = 11;
    (void)kit_add_used(KIT_KIND, costbook_kit_run(40));
    (void)kit_add_used(KIT_KIND + 1, costbook_kit_memory(900));
    answer = costbook_kit_ask(&question);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_RUN], COSTBOOK_FROM_KIND);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_MEMORY], COSTBOOK_FROM_CLASS);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_NETWORK], COSTBOOK_FROM_FIRST);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_SPACE], COSTBOOK_FROM_NOTHING);
    CHECK_EQ_U64(test, answer.value.memory_kib, 900);
    CHECK_EQ_U64(test, answer.value.network_kib, 11);
}

static void t_a_class_and_a_kind_with_one_number_are_two_rows(ctest_t *test) {
    costbook_question question = costbook_kit_question(9);
    costbook_kit_begin(8);
    (void)kit_add_used(KIT_CLASS, costbook_kit_run(40));
    question.job_class = 9;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).source.of[COSTBOOK_RUN], COSTBOOK_FROM_NOTHING);
    CHECK_EQ_U64(test, kit_used_rows(), 2);
}

static void t_a_kind_does_not_get_the_row_of_a_class_with_its_number(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_CLASS);
    costbook_kit_begin(8);
    (void)kit_add_used(0, costbook_kit_run(40));
    question.job_class = 9;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).source.of[COSTBOOK_RUN], COSTBOOK_FROM_NOTHING);
}

static void t_a_job_without_a_kind_enters_its_class_only(ctest_t *test) {
    costbook_kit_begin(8);
    (void)kit_add_used(0, costbook_kit_run(40));
    CHECK_EQ_U64(test, kit_used_rows(), 1);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(0).source.of[COSTBOOK_RUN], COSTBOOK_FROM_CLASS);
}

static void add_at_speed(uint32_t time_ms, uint32_t speed_milli) {
    costbook_end end = costbook_kit_end(KIT_KIND, costbook_kit_run(time_ms));
    end.used.processor_ms = time_ms;
    end.used.memory_kib = time_ms;
    end.speed_milli = speed_milli;
    (void)costbook_kit_add(&end);
}

static void t_times_are_kept_at_the_reference_speed(ctest_t *test) {
    kit_answer answer;
    costbook_kit_begin(8);
    add_at_speed(2000, 500);
    answer = costbook_kit_ask_kind(KIT_KIND);
    CHECK_EQ_U64(test, answer.value.run_ms, 1000);
    CHECK_EQ_U64(test, answer.value.processor_ms, 1000);
    CHECK_EQ_U64(test, answer.value.memory_kib, 2000);
    costbook_kit_begin(8);
    add_at_speed(2000, 1000);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, 2000);
}

static void t_a_new_kind_gets_its_class_at_the_reference_speed(ctest_t *test) {
    costbook_kit_begin(8);
    add_at_speed(2000, 500);
    add_at_speed(1000, 1000);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND + 1).value.run_ms, 1000);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND + 1).source.of[COSTBOOK_RUN], COSTBOOK_FROM_CLASS);
}

static void t_speeds_at_the_edges(ctest_t *test) {
    costbook_kit_begin(8);
    add_at_speed(1, 500);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, 1);
    costbook_kit_begin(8);
    add_at_speed(DEMAND_LARGEST, UINT32_MAX);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, DEMAND_LARGEST);
    costbook_kit_begin(8);
    add_at_speed(2000, 0);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.memory_kib, 2000);
}

static void t_new_behaviour_is_followed_within_9_ends(ctest_t *test) {
    costbook_kit_begin(8);
    for (uint32_t index = 0; index < 100; index++) (void)kit_add_used(KIT_KIND, costbook_kit_run(1000));
    for (uint32_t index = 0; index < 8; index++) (void)kit_add_used(KIT_KIND, costbook_kit_run(9000));
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, 1000);
    (void)kit_add_used(KIT_KIND, costbook_kit_run(9000));
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, 9000);
}

static void t_an_unknown_figure_stays_unknown(ctest_t *test) {
    kit_answer answer;
    costbook_kit_begin(8);
    (void)kit_add_used(KIT_KIND, costbook_kit_run(50));
    (void)kit_add_used(KIT_KIND, costbook_kit_run(60));
    (void)kit_add_used(KIT_KIND, costbook_kit_run(70));
    for (uint32_t index = 0; index < 20; index++) (void)kit_add_used(KIT_KIND, kit_nothing());
    answer = costbook_kit_ask_kind(KIT_KIND);
    CHECK_EQ_U64(test, answer.value.run_ms, 60);
    CHECK_EQ_U64(test, answer.value.memory_kib, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, answer.value.safe_memory_kib, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_SAFE_MEMORY], COSTBOOK_FROM_NOTHING);
}

static void t_a_zero_is_a_value(ctest_t *test) {
    costbook_kit_begin(8);
    (void)kit_add_used(KIT_KIND, costbook_kit_run(0));
    (void)kit_add_used(KIT_KIND, costbook_kit_run(0));
    (void)kit_add_used(KIT_KIND, costbook_kit_run(500));
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.run_ms, 0);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).source.of[COSTBOOK_RUN], COSTBOOK_FROM_KIND);
}

CTEST_SUITE("costbook_expect",
            {"an_empty_book_gives_the_first_values", t_an_empty_book_gives_the_first_values},
            {"a_class_answers_for_a_new_kind", t_a_class_answers_for_a_new_kind},
            {"a_kind_answers_before_its_class", t_a_kind_answers_before_its_class},
            {"each_figure_takes_its_own_step", t_each_figure_takes_its_own_step},
            {"a_class_and_a_kind_with_one_number_are_two_rows", t_a_class_and_a_kind_with_one_number_are_two_rows},
            {"a_kind_does_not_get_the_row_of_a_class_with_its_number", t_a_kind_does_not_get_the_row_of_a_class_with_its_number},
            {"a_job_without_a_kind_enters_its_class_only", t_a_job_without_a_kind_enters_its_class_only},
            {"times_are_kept_at_the_reference_speed", t_times_are_kept_at_the_reference_speed},
            {"a_new_kind_gets_its_class_at_the_reference_speed", t_a_new_kind_gets_its_class_at_the_reference_speed},
            {"speeds_at_the_edges", t_speeds_at_the_edges},
            {"new_behaviour_is_followed_within_9_ends", t_new_behaviour_is_followed_within_9_ends},
            {"an_unknown_figure_stays_unknown", t_an_unknown_figure_stays_unknown},
            {"a_zero_is_a_value", t_a_zero_is_a_value})
