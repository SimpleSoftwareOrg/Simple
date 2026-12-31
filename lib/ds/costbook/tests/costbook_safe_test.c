#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/costbook/tests/costbook_kit.h"

static void add_memory(uint64_t kind, uint32_t memory_kib, uint32_t times) {
    for (uint32_t index = 0; index < times; index++) (void)kit_add_used(kind, costbook_kit_memory(memory_kib));
}

static void t_a_safe_value_is_the_highest_of_16_and_the_margin(ctest_t *test) {
    kit_answer answer;
    costbook_kit_begin(8);
    add_memory(KIT_KIND, 70000, 1);
    add_memory(KIT_KIND, 10000, 15);
    answer = costbook_kit_ask_kind(KIT_KIND);
    CHECK_EQ_U64(test, answer.value.safe_memory_kib, 70000 + KIT_MARGIN);
    CHECK_EQ_U64(test, answer.value.memory_kib, 10000);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_SAFE_MEMORY], COSTBOOK_FROM_KIND);
    add_memory(KIT_KIND, 10000, 1);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.safe_memory_kib, 10000 + KIT_MARGIN);
}

static void t_a_safe_disk_space_is_made_the_same_way(ctest_t *test) {
    demand used = kit_nothing();
    kit_answer answer;
    costbook_kit_begin(8);
    used.space_kib = 600;
    (void)kit_add_used(KIT_KIND, used);
    answer = costbook_kit_ask_kind(KIT_KIND);
    CHECK_EQ_U64(test, answer.value.safe_space_kib, 600 + KIT_MARGIN);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_SAFE_SPACE], COSTBOOK_FROM_KIND);
    CHECK_EQ_U64(test, answer.value.safe_memory_kib, DEMAND_UNKNOWN);
}

static void t_under_3_values_the_larger_of_kind_and_class_counts(ctest_t *test) {
    costbook_kit_begin(8);
    add_memory(KIT_KIND + 1, 90000, 1);
    add_memory(KIT_KIND, 10000, 2);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.safe_memory_kib, 90000 + KIT_MARGIN);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).source.of[COSTBOOK_SAFE_MEMORY], COSTBOOK_FROM_CLASS);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND + 1).value.safe_memory_kib, 90000 + KIT_MARGIN);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND + 1).source.of[COSTBOOK_SAFE_MEMORY], COSTBOOK_FROM_KIND);
    add_memory(KIT_KIND, 10000, 1);
    CHECK_EQ_U64(test, costbook_kit_ask_kind(KIT_KIND).value.safe_memory_kib, 10000 + KIT_MARGIN);
}

static void add_stopped(costbook_stop stop, uint32_t memory_kib) {
    costbook_end end = costbook_kit_end(KIT_KIND, costbook_kit_memory(memory_kib));
    end.stop = stop;
    (void)costbook_kit_add(&end);
}

static void answers_as(ctest_t *test, uint64_t kind, const kit_answer *wanted) {
    kit_answer answer = costbook_kit_ask_kind(kind);
    CHECK_EQ_MEM(test, &answer, sizeof answer, wanted, sizeof *wanted);
}

static void asks_for(ctest_t *test, const costbook_question *question, uint32_t safe_kib, costbook_from from) {
    kit_answer answer = costbook_kit_ask(question);
    CHECK_EQ_U64(test, answer.value.safe_memory_kib, safe_kib);
    CHECK_EQ_U64(test, answer.source.of[COSTBOOK_SAFE_MEMORY], from);
}

static void t_a_job_stopped_for_memory_asks_for_twice_as_much(ctest_t *test) {
    costbook_question again = costbook_kit_question(KIT_KIND);
    kit_answer other;
    costbook_kit_begin(8);
    add_memory(KIT_KIND + 1, 100000, 3);
    other = costbook_kit_ask_kind(KIT_KIND + 2);
    add_stopped(COSTBOOK_STOPPED_FOR_MEMORY, 132768);
    again.stopped_at_memory_kib = 132768;
    asks_for(test, &again, 265536, COSTBOOK_FROM_STOP);
    answers_as(test, KIT_KIND + 2, &other);
    answers_as(test, KIT_KIND, &other);
}

static void t_a_job_stopped_for_disk_space_is_not_entered(ctest_t *test) {
    costbook_question again = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    add_stopped(COSTBOOK_STOPPED_FOR_SPACE, 50);
    CHECK_EQ_U64(test, kit_used_rows(), 0);
    again.stopped_at_space_kib = 700;
    CHECK_EQ_U64(test, costbook_kit_ask(&again).value.safe_space_kib, 1400);
    CHECK_EQ_U64(test, costbook_kit_ask(&again).value.safe_memory_kib, DEMAND_UNKNOWN);
}

static void t_twice_as_much_never_lowers_a_safe_value(ctest_t *test) {
    costbook_question again = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    add_memory(KIT_KIND, 100000, 3);
    again.stopped_at_memory_kib = 1000;
    asks_for(test, &again, 100000 + KIT_MARGIN, COSTBOOK_FROM_KIND);
}

static void t_a_job_that_once_fitted_is_never_too_large(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    add_memory(KIT_KIND, 99990, 3);
    question.largest_memory_kib = 100000;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_memory_kib, 100000);
    question.largest_memory_kib = 99990;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_memory_kib, 99990);
    question.largest_memory_kib = 99989;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_memory_kib, 99990 + KIT_MARGIN);
}

static void t_a_safe_disk_space_is_cut_to_the_largest_machine(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    demand used = kit_nothing();
    costbook_kit_begin(8);
    used.space_kib = 99990;
    (void)kit_add_used(KIT_KIND, used);
    question.largest_memory_kib = 50;
    question.largest_space_kib = 100000;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_space_kib, 100000);
    question.largest_space_kib = 99989;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_space_kib, 99990 + KIT_MARGIN);
}

static void t_a_repeat_is_cut_until_the_largest_machine_was_too_small(ctest_t *test) {
    costbook_question again = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    again.first.safe_memory_kib = 1000;
    again.largest_memory_kib = 64000;
    again.stopped_at_memory_kib = 40000;
    CHECK_EQ_U64(test, costbook_kit_ask(&again).value.safe_memory_kib, 64000);
    again.first.safe_memory_kib = DEMAND_UNKNOWN;
    CHECK_EQ_U64(test, costbook_kit_ask(&again).value.safe_memory_kib, 64000);
    again.stopped_at_memory_kib = 64000;
    CHECK_EQ_U64(test, costbook_kit_ask(&again).value.safe_memory_kib, 128000);
}

static void t_a_first_value_is_neither_raised_nor_cut(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    question.first.safe_memory_kib = 70000;
    question.largest_memory_kib = 64000;
    asks_for(test, &question, 70000, COSTBOOK_FROM_FIRST);
}

static void t_the_largest_values_stay_known(ctest_t *test) {
    costbook_question question = costbook_kit_question(KIT_KIND);
    costbook_kit_begin(8);
    add_memory(KIT_KIND, DEMAND_LARGEST, 1);
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.memory_kib, DEMAND_LARGEST);
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_memory_kib, DEMAND_LARGEST);
    question.stopped_at_memory_kib = DEMAND_LARGEST;
    question.stopped_at_space_kib = DEMAND_LARGEST;
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_memory_kib, DEMAND_LARGEST);
    CHECK_EQ_U64(test, costbook_kit_ask(&question).value.safe_space_kib, DEMAND_LARGEST);
}

CTEST_SUITE("costbook_safe",
            {"a_safe_value_is_the_highest_of_16_and_the_margin", t_a_safe_value_is_the_highest_of_16_and_the_margin},
            {"a_safe_disk_space_is_made_the_same_way", t_a_safe_disk_space_is_made_the_same_way},
            {"under_3_values_the_larger_of_kind_and_class_counts", t_under_3_values_the_larger_of_kind_and_class_counts},
            {"a_job_stopped_for_memory_asks_for_twice_as_much", t_a_job_stopped_for_memory_asks_for_twice_as_much},
            {"a_job_stopped_for_disk_space_is_not_entered", t_a_job_stopped_for_disk_space_is_not_entered},
            {"twice_as_much_never_lowers_a_safe_value", t_twice_as_much_never_lowers_a_safe_value},
            {"a_job_that_once_fitted_is_never_too_large", t_a_job_that_once_fitted_is_never_too_large},
            {"a_safe_disk_space_is_cut_to_the_largest_machine", t_a_safe_disk_space_is_cut_to_the_largest_machine},
            {"a_repeat_is_cut_until_the_largest_machine_was_too_small", t_a_repeat_is_cut_until_the_largest_machine_was_too_small},
            {"a_first_value_is_neither_raised_nor_cut", t_a_first_value_is_neither_raised_nor_cut},
            {"the_largest_values_stay_known", t_the_largest_values_stay_known})
