#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/noticeladder/noticeladder.h"

enum { NOW = 1000000, LONG = 1000000, ALL = 15, NO_AGENT = 14, NO_LEAD = 13, UNKNOWN = 9, REACHES = 4 };

enum { AGENT = NOTICELADDER_AGENT, LEAD = NOTICELADDER_LEAD, OWNERS = NOTICELADDER_OWNERS, PERSON = NOTICELADDER_PERSON };

enum { REFUSED = NOTICELADDER_REFUSED, STAY = NOTICELADDER_STAY, GO_TO = NOTICELADDER_GO, END = NOTICELADDER_END };

typedef struct ladder_case {
    const noticeladder_row *row;
    noticeladder_entry entry;
    uint64_t now_s;
    noticeladder_answer answer;
} ladder_case;

static const noticeladder_row g_usual = {{AGENT, LEAD, OWNERS}, {NOTICELADDER_AGENT_MINUTES, NOTICELADDER_LEAD_MINUTES, 0}};
static const noticeladder_row g_owners = {{OWNERS}, {0}};
static const noticeladder_row g_person = {{PERSON}, {0}};
static const noticeladder_row g_no_lead = {{AGENT, OWNERS}, {10}};
static const noticeladder_row g_person_first = {{PERSON, LEAD, OWNERS}, {30, 30, 0}};
static const noticeladder_row g_longest = {{AGENT, LEAD, OWNERS}, {UINT32_MAX, 30, 0}};

static void expect(ctest_t *test, const ladder_case *one) {
    noticeladder_answer answer = noticeladder_next(one->row, &one->entry, one->now_s);
    CHECK_EQ_U64(test, answer.move, one->answer.move);
    CHECK_EQ_U64(test, answer.step, one->answer.step);
    CHECK_EQ_U64(test, answer.tell, one->answer.tell);
    CHECK_EQ_U64(test, answer.until_s, one->answer.until_s);
}

static void expect_all(ctest_t *test, const ladder_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) expect(test, &cases[index]);
}

static void t_nobody_solved_it_so_the_owner_hears_it_after_forty_minutes(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {0, 0, ALL, false, false}, NOW, {NOW + 600, GO_TO, AGENT, 1}},
        {&g_usual, {NOW, AGENT, ALL, false, false}, NOW, {NOW + 600, STAY, AGENT, 0}},
        {&g_usual, {NOW, AGENT, ALL, false, false}, NOW + 599, {NOW + 600, STAY, AGENT, 0}},
        {&g_usual, {NOW, AGENT, ALL, false, false}, NOW + 600, {NOW + 2400, GO_TO, LEAD, 2}},
        {&g_usual, {NOW + 600, LEAD, ALL, false, false}, NOW + 2399, {NOW + 2400, STAY, LEAD, 0}},
        {&g_usual, {NOW + 600, LEAD, ALL, false, false}, NOW + 2400, {0, GO_TO, OWNERS, 4}},
        {&g_usual, {NOW + 2400, OWNERS, ALL, false, false}, NOW + LONG, {0, END, OWNERS, 0}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_ended_run_is_passed_over(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {0, 0, NO_AGENT, false, false}, NOW, {NOW + 1800, GO_TO, LEAD, 2}},
        {&g_usual, {NOW, AGENT, NO_AGENT, false, false}, NOW + 180, {NOW + 1980, GO_TO, LEAD, 2}},
        {&g_usual, {NOW, LEAD, NO_LEAD, false, false}, NOW + 1, {0, GO_TO, OWNERS, 4}},
        {&g_usual, {0, 0, 0, false, false}, NOW, {0, GO_TO, OWNERS, 4}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_change_does_not_start_the_ladder_again(ctest_t *test) {
    static const uint32_t reaches[REACHES] = {ALL, NO_AGENT, 3, 2};
    for (uint32_t index = 0; index < REACHES; index++) {
        ladder_case waiting = {&g_usual, {NOW, LEAD, reaches[index], false, false}, NOW + 60, {NOW + 1800, STAY, LEAD, 0}};
        ladder_case held = {&g_usual, {NOW, LEAD, reaches[index], true, false}, NOW + 60, {0, END, LEAD, 0}};
        expect(test, &waiting);
        expect(test, &held);
    }
}

static void t_nobody_is_told_again_at_the_last_step(ctest_t *test) {
    for (uint32_t reachable = 0; reachable <= ALL; reachable++) {
        for (uint32_t facts = 0; facts < 4; facts++) {
            ladder_case last = {&g_usual, {NOW, OWNERS, reachable, facts % 2 == 1, facts >= 2}, NOW + 60, {0, END, OWNERS, 0}};
            expect(test, &last);
        }
    }
}

static void t_users_hurt_reaches_all_steps_at_once(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {0, 0, ALL, false, true}, NOW, {0, GO_TO, OWNERS, 7}},
        {&g_usual, {0, 0, NO_AGENT, false, true}, NOW, {0, GO_TO, OWNERS, 6}},
        {&g_usual, {NOW, AGENT, ALL, false, true}, NOW + 1, {0, GO_TO, OWNERS, 6}},
        {&g_usual, {NOW, LEAD, ALL, false, true}, NOW + 1, {0, GO_TO, OWNERS, 4}},
        {&g_usual, {0, 0, 0, false, true}, NOW, {0, GO_TO, OWNERS, 4}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_held_kind_ends_at_the_lead(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {NOW, AGENT, ALL, true, false}, NOW + 599, {NOW + 600, STAY, AGENT, 0}},
        {&g_usual, {NOW, AGENT, ALL, true, false}, NOW + 600, {0, GO_TO, LEAD, 2}},
        {&g_usual, {NOW, LEAD, ALL, true, false}, NOW + LONG, {0, END, LEAD, 0}},
        {&g_usual, {0, 0, ALL, true, true}, NOW, {0, GO_TO, LEAD, 3}},
        {&g_owners, {0, 0, ALL, true, false}, NOW, {0, GO_TO, LEAD, 2}},
        {&g_person, {0, 0, ALL, true, false}, NOW, {0, GO_TO, LEAD, 2}},
        {&g_owners, {NOW, LEAD, ALL, true, false}, NOW + LONG, {0, END, LEAD, 0}},
        {&g_no_lead, {NOW, AGENT, ALL, true, false}, NOW + 600, {0, GO_TO, LEAD, 2}},
        {&g_person_first, {0, 0, ALL, true, false}, NOW, {0, GO_TO, LEAD, 2}},
        {&g_person_first, {0, 0, ALL, true, true}, NOW, {0, GO_TO, LEAD, 2}},
        {&g_person_first, {NOW, PERSON, ALL, true, false}, NOW + 1799, {NOW + 1800, STAY, PERSON, 0}},
        {&g_person_first, {NOW, PERSON, ALL, true, false}, NOW + 1800, {0, GO_TO, LEAD, 2}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_held_kind_without_a_lead_goes_on(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {NOW, AGENT, NO_LEAD, true, false}, NOW + 600, {0, GO_TO, OWNERS, 4}},
        {&g_usual, {NOW, LEAD, NO_LEAD, true, false}, NOW + 1, {0, GO_TO, OWNERS, 4}},
        {&g_owners, {0, 0, NO_LEAD, true, false}, NOW, {0, GO_TO, OWNERS, 4}},
        {&g_owners, {NOW, LEAD, NO_LEAD, true, false}, NOW + 1, {0, GO_TO, OWNERS, 4}},
        {&g_usual, {0, 0, NO_LEAD, true, true}, NOW, {0, GO_TO, OWNERS, 5}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_kind_no_longer_held_goes_on(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {NOW, LEAD, ALL, true, false}, NOW + 1800, {0, END, LEAD, 0}},
        {&g_usual, {NOW, LEAD, ALL, false, false}, NOW + 1800, {0, GO_TO, OWNERS, 4}},
        {&g_no_lead, {NOW, LEAD, ALL, true, false}, NOW + 1, {0, END, LEAD, 0}},
        {&g_no_lead, {NOW, LEAD, ALL, false, false}, NOW + 1, {0, GO_TO, OWNERS, 4}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_named_person_can_come_first(ctest_t *test) {
    static const ladder_case one = {&g_person_first, {0, 0, ALL, false, false}, NOW, {NOW + 1800, GO_TO, PERSON, 8}};
    expect(test, &one);
}

static void t_a_step_that_is_not_in_the_row_begins_at_the_first(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {NOW, PERSON, ALL, false, false}, NOW + 5, {NOW + 605, GO_TO, AGENT, 1}},
        {&g_usual, {NOW, UNKNOWN, ALL, false, false}, NOW + 5, {NOW + 605, GO_TO, AGENT, 1}},
        {&g_person_first, {NOW, AGENT, ALL, false, false}, NOW + 5, {NOW + 1805, GO_TO, PERSON, 8}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_row_without_a_person_at_the_end_is_refused(ctest_t *test) {
    static const noticeladder_row rows[] = {
        {{0}, {0}},
        {{AGENT}, {0}},
        {{LEAD}, {0}},
        {{AGENT, LEAD}, {10, 30}},
        {{OWNERS, LEAD}, {5}},
        {{AGENT, 0, OWNERS}, {10}},
        {{0, LEAD, OWNERS}, {0, 30}},
        {{AGENT, AGENT, OWNERS}, {10, 10}},
        {{OWNERS, LEAD, OWNERS}, {10, 10}},
        {{AGENT, LEAD, PERSON + 1}, {10, 30}},
        {{UNKNOWN, OWNERS}, {10}},
        {{AGENT, LEAD, OWNERS}, {0, 30}},
        {{AGENT, LEAD, OWNERS}, {10, 0}},
        {{OWNERS, 0, LEAD}, {5, 0, 30}},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        ladder_case refused = {&rows[index], {NOW, AGENT, ALL, false, false}, NOW, {0, REFUSED, 0, 0}};
        CHECK(test, !noticeladder_row_ok(&rows[index]));
        expect(test, &refused);
    }
}

static void t_a_row_may_be_short_and_in_any_order(ctest_t *test) {
    static const noticeladder_row rows[] = {{{LEAD, OWNERS}, {30}}, {{OWNERS, PERSON}, {1}}, {{OWNERS, AGENT, PERSON}, {1, 1, 0}}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) CHECK(test, noticeladder_row_ok(&rows[index]));
    CHECK(test, noticeladder_row_ok(&g_usual));
    CHECK(test, noticeladder_row_ok(&g_owners));
    CHECK(test, noticeladder_row_ok(&g_person));
    CHECK(test, noticeladder_row_ok(&g_no_lead));
    CHECK(test, noticeladder_row_ok(&g_person_first));
}

static void t_a_clock_that_goes_back_changes_nothing(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {NOW, AGENT, ALL, false, false}, 0, {NOW + 600, STAY, AGENT, 0}},
        {&g_usual, {NOW, AGENT, ALL, false, false}, NOW - 1, {NOW + 600, STAY, AGENT, 0}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_largest_times_do_not_overflow(ctest_t *test) {
    static const ladder_case cases[] = {
        {&g_usual, {UINT64_MAX, AGENT, ALL, false, false}, UINT64_MAX, {UINT64_MAX, STAY, AGENT, 0}},
        {&g_usual, {UINT64_MAX - 599, AGENT, ALL, false, false}, UINT64_MAX, {UINT64_MAX, STAY, AGENT, 0}},
        {&g_usual, {UINT64_MAX - 600, AGENT, ALL, false, false}, UINT64_MAX, {UINT64_MAX, GO_TO, LEAD, 2}},
        {&g_usual, {0, AGENT, ALL, false, false}, UINT64_MAX, {UINT64_MAX, GO_TO, LEAD, 2}},
        {&g_longest, {0, AGENT, ALL, false, false}, 257698037699, {257698037700, STAY, AGENT, 0}},
        {&g_longest, {0, AGENT, ALL, false, false}, 257698037700, {257698039500, GO_TO, LEAD, 2}},
    };
    expect_all(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_numbers_never_change(ctest_t *test) {
    CHECK_EQ_U64(test, AGENT * 1000 + LEAD * 100 + OWNERS * 10 + PERSON, 1234);
    CHECK_EQ_U64(test, NOTICELADDER_TO_AGENT * 10 + NOTICELADDER_TO_LEAD, 12);
    CHECK_EQ_U64(test, NOTICELADDER_TO_OWNERS * 10 + NOTICELADDER_TO_PERSON, 48);
    CHECK_EQ_U64(test, NOTICELADDER_AGENT_MINUTES, 10);
    CHECK_EQ_U64(test, NOTICELADDER_LEAD_MINUTES, 30);
    CHECK_EQ_U64(test, NOTICELADDER_STAGES, 3);
}

CTEST_SUITE("noticeladder",
            {"nobody_solved_it_so_the_owner_hears_it_after_forty_minutes", t_nobody_solved_it_so_the_owner_hears_it_after_forty_minutes},
            {"an_ended_run_is_passed_over", t_an_ended_run_is_passed_over},
            {"a_change_does_not_start_the_ladder_again", t_a_change_does_not_start_the_ladder_again},
            {"nobody_is_told_again_at_the_last_step", t_nobody_is_told_again_at_the_last_step},
            {"users_hurt_reaches_all_steps_at_once", t_users_hurt_reaches_all_steps_at_once},
            {"a_held_kind_ends_at_the_lead", t_a_held_kind_ends_at_the_lead},
            {"a_held_kind_without_a_lead_goes_on", t_a_held_kind_without_a_lead_goes_on},
            {"a_kind_no_longer_held_goes_on", t_a_kind_no_longer_held_goes_on},
            {"a_named_person_can_come_first", t_a_named_person_can_come_first},
            {"a_step_that_is_not_in_the_row_begins_at_the_first", t_a_step_that_is_not_in_the_row_begins_at_the_first},
            {"a_row_without_a_person_at_the_end_is_refused", t_a_row_without_a_person_at_the_end_is_refused},
            {"a_row_may_be_short_and_in_any_order", t_a_row_may_be_short_and_in_any_order},
            {"a_clock_that_goes_back_changes_nothing", t_a_clock_that_goes_back_changes_nothing},
            {"the_largest_times_do_not_overflow", t_the_largest_times_do_not_overflow},
            {"the_numbers_never_change", t_the_numbers_never_change})
