#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/attention/tests/attention_kit.h"

enum { MOST_STEPS = 4, BEGIN = ATTENTION_BEGIN, END = ATTENTION_END, ANSWER = ATTENTION_ANSWER, TIME = ATTENTION_TIME };

typedef struct look_case {
    attention_kit_step steps[MOST_STEPS];
    uint32_t count;
    attention_spent spent;
} look_case;

static attention g_person;
static attention g_before;

static void check_day(ctest_t *test, uint32_t day, attention_spent want) {
    attention_spent got = attention_on(&g_person, day);
    CHECK_EQ_U64(test, got.seconds, want.seconds);
    CHECK_EQ_U64(test, got.decisions, want.decisions);
}

static void check_seconds(ctest_t *test, uint32_t day, uint32_t seconds) {
    check_day(test, day, (attention_spent){seconds, 0});
}

static void check_cases(ctest_t *test, const look_case *cases, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, attention_kit_run(&g_person, cases[index].steps, cases[index].count));
        check_day(test, 100, cases[index].spent);
    }
}

static void begin(ctest_t *test, attention_kit_step step) {
    CHECK(test, attention_kit_run(&g_person, &step, 1));
}

static void then(ctest_t *test, attention_kit_step step) {
    attention_sign sign = attention_kit_sign(step);
    CHECK(test, attention_add(&g_person, &sign));
}

static void t_a_window_left_open_over_night_counts_five_minutes(ctest_t *test) {
    begin(test, (attention_kit_step){100, 79200, BEGIN, 1});
    then(test, (attention_kit_step){101, 28800, END, 1});
    check_seconds(test, 100, 300);
    check_seconds(test, 101, 0);
}

static void t_two_windows_count_once(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 1}, {100, 60, BEGIN, 2}, {100, 90, END, 1}, {100, 120, END, 2}}, 4, {120, 0}},
        {{{100, 0, BEGIN, 1}, {100, 60, BEGIN, 2}, {100, 100, ANSWER, 2}, {100, 200, END, 1}}, 4, {100, 1}},
    };
    check_cases(test, cases, 2);
}

static void t_a_look_ends_at_the_end_the_answer_or_the_next_begin(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 1}, {100, 40, END, 1}, {100, 100, END, 1}}, 3, {40, 0}},
        {{{100, 0, BEGIN, 1}, {100, 30, ANSWER, 1}, {100, 200, END, 1}}, 3, {30, 1}},
        {{{100, 0, BEGIN, 1}, {100, 50, BEGIN, 2}, {100, 70, END, 2}}, 3, {70, 0}},
    };
    check_cases(test, cases, 3);
}

static void t_five_minutes_are_the_most_without_a_sign(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 1}, {100, 299, END, 1}}, 2, {299, 0}},
        {{{100, 0, BEGIN, 1}, {100, 300, END, 1}}, 2, {300, 0}},
        {{{100, 0, BEGIN, 1}, {100, 301, END, 1}}, 2, {300, 0}},
    };
    check_cases(test, cases, 3);
}

static void t_a_sign_for_another_entry_begins_the_five_minutes_anew(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 1}, {100, 10, BEGIN, 2}, {100, 300, END, 1}, {100, 590, END, 2}}, 4, {590, 0}},
        {{{100, 0, BEGIN, 1}, {100, 10, BEGIN, 2}, {100, 590, END, 2}}, 3, {310, 0}},
        {{{100, 0, BEGIN, 2}, {100, 200, ANSWER, 1}, {100, 450, END, 2}}, 3, {450, 1}},
    };
    check_cases(test, cases, 3);
}

static void t_a_look_that_ended_by_silence_stays_ended(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 2}, {100, 400, END, 1}, {100, 500, END, 2}}, 3, {300, 0}},
        {{{100, 0, BEGIN, 2}, {100, 300, END, 1}, {100, 400, END, 2}}, 3, {300, 0}},
        {{{100, 0, BEGIN, 1}, {100, 400, BEGIN, 1}, {100, 500, END, 1}}, 3, {400, 0}},
    };
    check_cases(test, cases, 3);
}

static void t_a_look_over_midnight_is_cut(ctest_t *test) {
    begin(test, (attention_kit_step){100, 86280, BEGIN, 1});
    then(test, (attention_kit_step){101, 180, END, 1});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 180);
    begin(test, (attention_kit_step){100, 86280, BEGIN, 1});
    then(test, (attention_kit_step){101, 0, TIME, 0});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 0);
    then(test, (attention_kit_step){101, 30, TIME, 0});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 30);
    then(test, (attention_kit_step){101, 180, END, 1});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 180);
}

static void t_the_rest_after_midnight_belongs_to_the_next_day(ctest_t *test) {
    begin(test, (attention_kit_step){100, 86280, BEGIN, 1});
    then(test, (attention_kit_step){103, 5, TIME, 0});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 180);
    check_seconds(test, 102, 0);
    check_seconds(test, 103, 0);
    begin(test, (attention_kit_step){100, 86280, BEGIN, 1});
    then(test, (attention_kit_step){101, 30, TIME, 0});
    then(test, (attention_kit_step){101, 180, END, 1});
    check_seconds(test, 100, 120);
    check_seconds(test, 101, 180);
    begin(test, (attention_kit_step){100, 86100, BEGIN, 1});
    then(test, (attention_kit_step){101, 0, END, 1});
    check_seconds(test, 100, 300);
    check_seconds(test, 101, 0);
}

static void t_the_time_alone_is_no_sign(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 0, BEGIN, 1}, {100, 200, TIME, 0}, {100, 400, TIME, 0}, {100, 450, END, 1}}, 4, {300, 0}},
        {{{100, 0, BEGIN, 1}, {100, 200, TIME, 0}, {100, 250, END, 1}}, 3, {250, 0}},
    };
    check_cases(test, cases, 2);
}

static void t_an_answer_without_a_look_is_a_decision(ctest_t *test) {
    static const look_case cases[] = {
        {{{100, 10, ANSWER, 1}, {100, 10, ANSWER, 1}, {100, 20, ANSWER, 2}}, 3, {0, 3}},
    };
    check_cases(test, cases, 1);
}

static void t_days_of_23_and_25_hours(ctest_t *test) {
    static const attention_sign signs[] = {
        {82700, 82800, 1, 100, ATTENTION_BEGIN},
        {82900, 172800, 1, 101, ATTENTION_END},
        {172750, 172800, 1, 101, ATTENTION_BEGIN},
        {172850, 259200, 1, 102, ATTENTION_END},
    };
    memset(&g_person, 0, sizeof g_person);
    for (uint32_t index = 0; index < 4; index++) CHECK(test, attention_add(&g_person, &signs[index]));
    check_seconds(test, 100, 100);
    check_seconds(test, 101, 150);
    check_seconds(test, 102, 50);
}

static void t_old_days_are_forgotten(ctest_t *test) {
    begin(test, (attention_kit_step){100, 0, BEGIN, 1});
    then(test, (attention_kit_step){100, 100, END, 1});
    then(test, (attention_kit_step){107, 0, TIME, 0});
    check_seconds(test, 100, 100);
    then(test, (attention_kit_step){108, 0, TIME, 0});
    check_seconds(test, 100, 0);
    then(test, (attention_kit_step){4000000000, 0, TIME, 0});
    check_seconds(test, 100, 0);
    begin(test, (attention_kit_step){100, 86280, BEGIN, 1});
    then(test, (attention_kit_step){109, 0, TIME, 0});
    for (uint32_t day = 100; day < 110; day++) check_seconds(test, day, 0);
}

static void t_a_jump_over_many_days_clears_them_all(ctest_t *test) {
    begin(test, (attention_kit_step){93, 0, BEGIN, 1});
    then(test, (attention_kit_step){93, 100, END, 1});
    then(test, (attention_kit_step){94, 0, BEGIN, 1});
    then(test, (attention_kit_step){94, 100, END, 1});
    then(test, (attention_kit_step){102, 0, TIME, 0});
    for (uint32_t day = 93; day < 103; day++) check_seconds(test, day, 0);
    begin(test, (attention_kit_step){94, 0, BEGIN, 1});
    then(test, (attention_kit_step){94, 100, END, 1});
    then(test, (attention_kit_step){109, 0, TIME, 0});
    for (uint32_t day = 102; day < 110; day++) check_seconds(test, day, 0);
}

static void t_the_row_of_eight_days_ago_is_used_again(ctest_t *test) {
    begin(test, (attention_kit_step){100, 0, BEGIN, 1});
    then(test, (attention_kit_step){100, 100, END, 1});
    then(test, (attention_kit_step){107, 86280, BEGIN, 1});
    then(test, (attention_kit_step){108, 60, END, 1});
    check_seconds(test, 100, 0);
    check_seconds(test, 107, 120);
    check_seconds(test, 108, 60);
    check_seconds(test, 109, 0);
}

static void t_a_sign_that_does_not_fit_is_refused(ctest_t *test) {
    static const attention_sign first = {1000, 2000, 1, 100, ATTENTION_BEGIN};
    static const attention_sign next_day = {2000, 3000, 1, 101, ATTENTION_BEGIN};
    static const attention_sign wrong[] = {
        {999, 2000, 1, 100, ATTENTION_BEGIN},  {1000, 2000, 1, 99, ATTENTION_BEGIN},  {2000, 2000, 1, 100, ATTENTION_BEGIN},
        {1000, 2001, 1, 100, ATTENTION_BEGIN}, {1999, 3000, 1, 101, ATTENTION_BEGIN}, {1000, 2000, 1, 100, (attention_kind)0},
        {1000, 2000, 1, 100, (attention_kind)5}, {2000, 2000, 1, 101, ATTENTION_BEGIN}, {2000, 3000, 1, 99, ATTENTION_BEGIN},
    };
    memset(&g_person, 0, sizeof g_person);
    CHECK(test, attention_add(&g_person, &first));
    memcpy(&g_before, &g_person, sizeof g_before);
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !attention_add(&g_person, &wrong[index]));
        CHECK_EQ_MEM(test, &g_person, sizeof g_person, &g_before, sizeof g_before);
    }
    CHECK(test, attention_add(&g_person, &next_day));
}

static void t_a_sign_before_the_last_time_is_refused(ctest_t *test) {
    attention_sign early = attention_kit_sign((attention_kit_step){100, 150, END, 2});
    begin(test, (attention_kit_step){100, 0, BEGIN, 1});
    then(test, (attention_kit_step){100, 200, TIME, 0});
    CHECK(test, !attention_add(&g_person, &early));
    then(test, (attention_kit_step){100, 250, END, 1});
    check_seconds(test, 100, 250);
}

static void t_before_the_first_look_nothing_is_kept(ctest_t *test) {
    static const attention_sign wrong[] = {{1000, 2000, 1, 100, (attention_kind)0}, {2000, 2000, 1, 100, ATTENTION_BEGIN}};
    static const attention_sign early[] = {{1000, 2000, 0, 100, ATTENTION_END}, {1000, 2000, 0, 100, ATTENTION_TIME}};
    memset(&g_person, 0, sizeof g_person);
    memset(&g_before, 0, sizeof g_before);
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, !attention_add(&g_person, &wrong[index]));
        CHECK(test, attention_add(&g_person, &early[index]));
        CHECK_EQ_MEM(test, &g_person, sizeof g_person, &g_before, sizeof g_before);
    }
}

static void t_the_largest_times_do_not_wrap(ctest_t *test) {
    static const attention_sign signs[] = {
        {UINT64_MAX - 400, UINT64_MAX, UINT64_MAX, UINT32_MAX, ATTENTION_BEGIN},
        {UINT64_MAX - 50, UINT64_MAX, UINT64_MAX, UINT32_MAX, ATTENTION_END},
    };
    memset(&g_person, 0, sizeof g_person);
    CHECK(test, attention_add(&g_person, &signs[0]));
    CHECK(test, attention_add(&g_person, &signs[1]));
    check_seconds(test, UINT32_MAX, 300);
}

CTEST_SUITE("attention_look",
            {"a_window_left_open_over_night_counts_five_minutes", t_a_window_left_open_over_night_counts_five_minutes},
            {"two_windows_count_once", t_two_windows_count_once},
            {"a_look_ends_at_the_end_the_answer_or_the_next_begin", t_a_look_ends_at_the_end_the_answer_or_the_next_begin},
            {"five_minutes_are_the_most_without_a_sign", t_five_minutes_are_the_most_without_a_sign},
            {"a_sign_for_another_entry_begins_the_five_minutes_anew", t_a_sign_for_another_entry_begins_the_five_minutes_anew},
            {"a_look_that_ended_by_silence_stays_ended", t_a_look_that_ended_by_silence_stays_ended},
            {"a_look_over_midnight_is_cut", t_a_look_over_midnight_is_cut},
            {"the_rest_after_midnight_belongs_to_the_next_day", t_the_rest_after_midnight_belongs_to_the_next_day},
            {"the_time_alone_is_no_sign", t_the_time_alone_is_no_sign},
            {"an_answer_without_a_look_is_a_decision", t_an_answer_without_a_look_is_a_decision},
            {"days_of_23_and_25_hours", t_days_of_23_and_25_hours},
            {"old_days_are_forgotten", t_old_days_are_forgotten},
            {"a_jump_over_many_days_clears_them_all", t_a_jump_over_many_days_clears_them_all},
            {"the_row_of_eight_days_ago_is_used_again", t_the_row_of_eight_days_ago_is_used_again},
            {"a_sign_that_does_not_fit_is_refused", t_a_sign_that_does_not_fit_is_refused},
            {"a_sign_before_the_last_time_is_refused", t_a_sign_before_the_last_time_is_refused},
            {"before_the_first_look_nothing_is_kept", t_before_the_first_look_nothing_is_kept},
            {"the_largest_times_do_not_wrap", t_the_largest_times_do_not_wrap})
