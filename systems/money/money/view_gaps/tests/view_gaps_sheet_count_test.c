#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_gaps/tests/view_gaps_sheet_kit.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { COUNT_FIRST = 20819 };

static void count_test_five(void) {
    view_gaps_test_reset(COUNT_FIRST);
    uint32_t line = view_gaps_test_line("Bar", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    for (uint32_t index = 0; index < 5; index++) {
        gaps->gap[index] = (costs_gap){.kind = index == 4 ? COSTS_GAP_BILL : COSTS_GAP_LINE, .line = {line}, .n_lines = 1,
                                       .nights = index == 4 ? 0u : (1u << index) | (1u << (index + 1u))};
        (void)snprintf(gaps->gap[index].key, sizeof gaps->gap[index].key, "q%u", index + 1u);
    }
    gaps->count = 5;
}

static void t_sum_has_no_row_when_nothing_is_missing(ctest_t *test) {
    bool accepted = false;
    view_gaps_test_reset(COUNT_FIRST);
    CHECK(test, !view_gaps_sheet_has(NULL, VIEW_GAPS_PART_QUESTIONS));
    CHECK(test, !view_gaps_sheet_has(view_gaps_test_gaps(), VIEW_GAPS_PART_SUM));
    CHECK(test, !view_gaps_sheet_has(view_gaps_test_gaps(), 0));
    CHECK(test, !view_gaps_sheet_has(view_gaps_test_gaps(), 3));
    CHECK_EQ_U64(test, view_gaps_test_collect(COUNT_FIRST, VIEW_GAPS_PART_SUM, &accepted), 0);
    CHECK(test, accepted);
}

static void t_sum_lists_only_the_first_three_questions(ctest_t *test) {
    count_test_five();
    CHECK(test, view_gaps_sheet_has(view_gaps_test_gaps(), VIEW_GAPS_PART_SUM));
    const char *json = view_gaps_test_written(COUNT_FIRST, VIEW_GAPS_PART_SUM);
    CHECK(test, view_gaps_test_says(json, "{\"id\":\"missing\",\"missing_count\":5,\"to_gaps\":\"money_gaps:2027-01\","));
    CHECK(test, view_gaps_test_says(json, "\"first\":[{\"name\":\"Bar\",\"nights_count\":2,\"first_day\":null},"
                                          "{\"name\":\"Bar\",\"nights_count\":2,\"first_day\":null},"
                                          "{\"name\":\"Bar\",\"nights_count\":2,\"first_day\":null}]"));
}

static void t_paging_steps_one_question_at_a_time(ctest_t *test) {
    count_test_five();
    CHECK_EQ_U64(test, view_gaps_sheet_before(NULL, core_str_from_cstr("q1")), 0);
    CHECK_EQ_U64(test, view_gaps_sheet_before(view_gaps_test_gaps(), core_str_from_cstr("")), 0);
    CHECK_EQ_U64(test, view_gaps_sheet_before(view_gaps_test_gaps(), core_str_from_cstr("q2")), 2);
    CHECK_EQ_U64(test, view_gaps_sheet_before(view_gaps_test_gaps(), core_str_from_cstr("lost")), 0);
    CHECK_EQ_U64(test, view_gaps_sheet_before(view_gaps_test_gaps(), core_str_from_cstr("q5")), 0);
    const char *first = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr(""), 1);
    CHECK(test, view_gaps_test_says(first, "\"id\":\"q1\"") && !view_gaps_test_says(first, "\"id\":\"q2\""));
    const char *second = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr("q1"), 1);
    CHECK(test, view_gaps_test_says(second, "\"id\":\"q2\"") && view_gaps_test_says(second, "\"place\":2,\"of_count\":5"));
    const char *last = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr("q4"), 1);
    CHECK(test, view_gaps_test_says(last, "\"id\":\"q5\""));
    const char *after_last = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr("q5"), 1);
    CHECK(test, view_gaps_test_says(after_last, "\"id\":\"q1\"") && !view_gaps_test_says(after_last, "\"id\":\"q5\""));
}

static void t_questions_emits_done_row_when_empty(ctest_t *test) {
    view_gaps_test_reset(COUNT_FIRST);
    const char *done = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr(""), 1);
    CHECK(test, view_gaps_test_says(done, "\"id\":\"done\",\"kind\":\"done\",\"nights_count\":0,\"same_days\":false,"
                                          "\"suggested\":false,\"month_day\":\"2027-01-01\",\"place\":0,\"of_count\":0,"
                                          "\"to_month\":\"money_month:2027-01\",\"vat_known\":true"));
    const char *after = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr("done"), 1);
    CHECK(test, view_gaps_test_says(after, "\"id\":\"done\""));
}

static void t_rest_counts_the_questions_still_ahead(ctest_t *test) {
    count_test_five();
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr(""), 1), 4);
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr("q1"), 1), 3);
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr("q4"), 1), 0);
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr("q5"), 1), 4);
}

static void t_counts_above_the_cap_are_cut(ctest_t *test) {
    bool accepted = false;
    view_gaps_test_reset(COUNT_FIRST);
    costs_gaps *gaps = view_gaps_test_gaps();
    for (uint32_t index = 0; index < COSTS_GAPS_MAX; index++) {
        gaps->gap[index].kind = COSTS_GAP_BILL;
        (void)snprintf(gaps->gap[index].key, sizeof gaps->gap[index].key, "b%u", index);
    }
    gaps->count = COSTS_GAPS_MAX;
    uint32_t edge = view_gaps_test_collect(COUNT_FIRST, VIEW_GAPS_PART_QUESTIONS, &accepted);
    CHECK(test, accepted && edge > 0);
    gaps->count = COSTS_GAPS_MAX + 5u;
    uint32_t over = view_gaps_test_collect(COUNT_FIRST, VIEW_GAPS_PART_QUESTIONS, &accepted);
    CHECK(test, accepted);
    CHECK_EQ_U64(test, over, edge);
}

static void t_together_cents_counts_entries_not_nights(ctest_t *test) {
    view_gaps_test_reset(COUNT_FIRST);
    uint32_t line = view_gaps_test_line("Ushers", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    costs_gaps *gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_LINE, .line = {line}, .n_lines = 1, .nights = 1u, .entries = 2u,
                               .each_cents = 10000, .each_number = 8u, .suggested = true, .key = "line-1"};
    gaps->count = 1u;
    const char *json = view_gaps_test_written(COUNT_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"nights_count\":1,") && view_gaps_test_says(json, "\"each_cents\":10000,"));
    CHECK(test, view_gaps_test_says(json, "\"together_cents\":20000,"));
}

static void t_counts_include_left_out(ctest_t *test) {
    view_gaps_test_reset(COUNT_FIRST);
    costs_gaps *gaps = view_gaps_test_gaps();
    for (uint32_t index = 0; index < COSTS_GAPS_MAX; index++) {
        gaps->gap[index].kind = COSTS_GAP_BILL;
        (void)snprintf(gaps->gap[index].key, sizeof gaps->gap[index].key, "b%u", index);
    }
    gaps->count = COSTS_GAPS_MAX;
    gaps->left_out = 2u;
    const char *sum = view_gaps_test_written(COUNT_FIRST, VIEW_GAPS_PART_SUM);
    CHECK(test, view_gaps_test_says(sum, "\"missing_count\":66,"));
    const char *page = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr(""), 1);
    CHECK(test, view_gaps_test_says(page, "\"of_count\":66,"));
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr(""), 1), 63u);
    const char *last = view_gaps_test_written_page(COUNT_FIRST, core_str_from_cstr("b62"), 1);
    CHECK(test, view_gaps_test_says(last, "\"id\":\"b63\"") && view_gaps_test_says(last, "\"to_gaps\":\"money_gaps:2027-01\""));
    CHECK_EQ_U64(test, view_gaps_test_rest(COUNT_FIRST, core_str_from_cstr("b62"), 1), 0u);
}

static void t_open_days_suppress_done_and_join_sum(ctest_t *test) {
    view_gaps_open open = {.day = {COUNT_FIRST + 1, COUNT_FIRST + 3}, .count = 2u};
    const char *ask_json;
    const char *sum_json;
    view_gaps_test_reset(COUNT_FIRST);
    ask_json = view_gaps_test_written_open(COUNT_FIRST, VIEW_GAPS_PART_QUESTIONS, &open);
    CHECK_EQ_STR(test, ask_json, "[]");
    sum_json = view_gaps_test_written_open(COUNT_FIRST, VIEW_GAPS_PART_SUM, &open);
    CHECK(test, view_gaps_test_says(sum_json, "\"missing_count\":2,"));
    CHECK(test, view_gaps_test_says(sum_json, "{\"name\":\"No event\",\"nights_count\":1,\"first_day\":\"2027-01-02\"}"));
    CHECK(test, view_gaps_test_says(sum_json, "{\"name\":\"No event\",\"nights_count\":1,\"first_day\":\"2027-01-04\"}"));
}

static void t_open_days_precede_gaps_and_cap_first_three(ctest_t *test) {
    view_gaps_open open = {.day = {COUNT_FIRST + 1, COUNT_FIRST + 3}, .count = 2u};
    const char *sum_json;
    count_test_five();
    sum_json = view_gaps_test_written_open(COUNT_FIRST, VIEW_GAPS_PART_SUM, &open);
    CHECK(test, view_gaps_test_says(sum_json, "\"missing_count\":7,"));
    CHECK(test, view_gaps_test_says(sum_json, "\"first\":[{\"name\":\"No event\",\"nights_count\":1,\"first_day\":\"2027-01-02\"},"
                                              "{\"name\":\"No event\",\"nights_count\":1,\"first_day\":\"2027-01-04\"},"
                                              "{\"name\":\"Bar\",\"nights_count\":2,\"first_day\":null}]"));
}

CTEST_SUITE("view_gaps_sheet_count",
            {"sum_has_no_row_when_nothing_is_missing", t_sum_has_no_row_when_nothing_is_missing},
            {"sum_lists_only_the_first_three_questions", t_sum_lists_only_the_first_three_questions},
            {"paging_steps_one_question_at_a_time", t_paging_steps_one_question_at_a_time},
            {"questions_emits_done_row_when_empty", t_questions_emits_done_row_when_empty},
            {"rest_counts_the_questions_still_ahead", t_rest_counts_the_questions_still_ahead},
            {"counts_above_the_cap_are_cut", t_counts_above_the_cap_are_cut},
            {"together_cents_counts_entries_not_nights", t_together_cents_counts_entries_not_nights},
            {"counts_include_left_out", t_counts_include_left_out},
            {"open_days_suppress_done_and_join_sum", t_open_days_suppress_done_and_join_sum},
            {"open_days_precede_gaps_and_cap_first_three", t_open_days_precede_gaps_and_cap_first_three})
