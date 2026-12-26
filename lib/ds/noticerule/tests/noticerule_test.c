#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/noticerule/noticerule.h"

enum { STEPS = 6, WAYS = 6, ACTIONS = 6, FACTS = 8, PROPOSALS = 4, CHOICES = 2, TIMES = 5, UNKNOWN_FACT = 8, END = 1000 };

static const uint64_t g_times[TIMES] = {0, END - 1, END, END + 1, UINT64_MAX};

static noticerule_row row_of(noticerule_action action, uint32_t may_claim, noticerule_way answer) {
    return (noticerule_row){.first = NOTICERULE_STEP_OWNERS, .action = action, .may_claim = may_claim, .answer = answer};
}

static noticerule_entry entry_of(uint32_t proposal, bool can_undo, uint64_t until) {
    return (noticerule_entry){.until = until, .choices = CHOICES, .proposal = proposal, .can_undo = can_undo};
}

static void t_a_fact_the_kind_may_not_claim_makes_no_sound(ctest_t *test) {
    for (uint32_t may_claim = 0; may_claim < FACTS; may_claim++) {
        noticerule_row asks = row_of(NOTICERULE_ACTION_LOOK, may_claim, NOTICERULE_WAY_OWN);
        noticerule_row tells = row_of(NOTICERULE_ACTION_NONE, may_claim, NOTICERULE_WAY_OWN);
        for (uint32_t facts = 0; facts < FACTS; facts++) {
            bool sounds = (facts & may_claim) != 0;
            CHECK_EQ_U64(test, noticerule_level(&asks, facts, 0), sounds ? NOTICERULE_NOW : NOTICERULE_FOR_YOU);
            CHECK_EQ_U64(test, noticerule_level(&tells, facts, 0), sounds ? NOTICERULE_NOW : NOTICERULE_NEWS);
        }
    }
}

static void t_each_of_the_three_facts_sounds_where_it_is_allowed(ctest_t *test) {
    noticerule_row quiet = row_of(NOTICERULE_ACTION_NONE, 0, NOTICERULE_WAY_OWN);
    noticerule_row loud = row_of(NOTICERULE_ACTION_NONE, 7, NOTICERULE_WAY_OWN);
    for (uint32_t fact = 1; fact < FACTS; fact *= 2) {
        CHECK_EQ_U64(test, noticerule_level(&loud, fact, 0), NOTICERULE_NOW);
        CHECK_EQ_U64(test, noticerule_level(&quiet, fact, 0), NOTICERULE_NEWS);
    }
}

static void t_an_unknown_fact_makes_no_sound(ctest_t *test) {
    noticerule_row all = row_of(NOTICERULE_ACTION_NONE, UINT32_MAX, NOTICERULE_WAY_OWN);
    CHECK_EQ_U64(test, noticerule_level(&all, UNKNOWN_FACT, 0), NOTICERULE_NEWS);
    CHECK_EQ_U64(test, noticerule_level(&all, UINT32_MAX - 7, 0), NOTICERULE_NEWS);
    CHECK_EQ_U64(test, noticerule_level(&all, UINT32_MAX, 0), NOTICERULE_NOW);
}

static void t_what_needs_an_action_is_for_you_and_the_rest_is_news(ctest_t *test) {
    for (uint32_t action = 0; action < ACTIONS; action++) {
        noticerule_row row = row_of((noticerule_action)action, 7, NOTICERULE_WAY_OWN);
        bool none = action == NOTICERULE_ACTION_NONE;
        CHECK_EQ_U64(test, noticerule_level(&row, 0, 0), none ? NOTICERULE_NEWS : NOTICERULE_FOR_YOU);
        CHECK_EQ_U64(test, noticerule_level(&row, 0, 1), NOTICERULE_FOR_YOU);
        CHECK_EQ_U64(test, noticerule_level(&row, 0, UINT32_MAX), NOTICERULE_FOR_YOU);
    }
}

static uint32_t decided_without_a_person(const noticerule_row *row, const noticerule_entry *entry) {
    uint32_t decided = 0;
    for (uint32_t index = 0; index < TIMES; index++) {
        decided += noticerule_silence(entry, g_times[index]) == NOTICERULE_TAKE ? 1u : 0u;
    }
    for (uint32_t step = 0; step < STEPS; step++) {
        decided += noticerule_counts(row, entry, (noticerule_step)step, NOTICERULE_WAY_LEAD) ? 1u : 0u;
        decided += noticerule_counts(row, entry, (noticerule_step)step, NOTICERULE_WAY_SILENCE) ? 1u : 0u;
    }
    return decided;
}

static uint32_t decided_for_all_proposals(const noticerule_row *row, uint32_t facts, bool can_undo) {
    uint32_t decided = 0;
    for (uint32_t proposal = 0; proposal < PROPOSALS; proposal++) {
        noticerule_entry entry = entry_of(proposal, can_undo, END);
        entry.facts = facts;
        decided += decided_without_a_person(row, &entry);
        entry.until = 0;
        decided += decided_without_a_person(row, &entry);
    }
    return decided;
}

static void check_row(ctest_t *test, const noticerule_row *row) {
    for (uint32_t facts = 0; facts < FACTS; facts++) {
        bool waits_for_a_person = facts % 2 == 1;
        uint32_t decided = decided_for_all_proposals(row, facts, true);
        CHECK_EQ_U64(test, decided_for_all_proposals(row, facts, false), 0);
        CHECK(test, waits_for_a_person ? decided == 0 : decided != 0);
    }
}

static void t_silence_never_decides_what_cannot_be_undone(ctest_t *test) {
    for (uint32_t action = 0; action < ACTIONS; action++) {
        for (uint32_t may_claim = 0; may_claim < FACTS; may_claim++) {
            for (uint32_t answer = 0; answer < WAYS; answer++) {
                noticerule_row row = row_of((noticerule_action)action, may_claim, (noticerule_way)answer);
                check_row(test, &row);
            }
        }
    }
}

static void t_the_wait_ends_at_exactly_its_second(ctest_t *test) {
    noticerule_entry proposes = entry_of(1, true, END);
    noticerule_entry asks = entry_of(0, true, END);
    noticerule_entry firm = entry_of(0, false, END);
    noticerule_entry last = entry_of(2, true, UINT64_MAX);
    for (uint32_t index = 0; index < TIMES; index++) {
        bool over = index >= 2;
        CHECK_EQ_U64(test, noticerule_silence(&proposes, g_times[index]), over ? NOTICERULE_TAKE : NOTICERULE_WAIT);
        CHECK_EQ_U64(test, noticerule_silence(&asks, g_times[index]), over ? NOTICERULE_STAY : NOTICERULE_WAIT);
        CHECK_EQ_U64(test, noticerule_silence(&firm, g_times[index]), over ? NOTICERULE_STAY : NOTICERULE_WAIT);
    }
    CHECK_EQ_U64(test, noticerule_silence(&last, UINT64_MAX - 1), NOTICERULE_WAIT);
    CHECK_EQ_U64(test, noticerule_silence(&last, UINT64_MAX), NOTICERULE_TAKE);
}

static void t_a_sender_that_contradicts_itself_waits_or_is_refused(ctest_t *test) {
    noticerule_entry asks = entry_of(0, true, END);
    noticerule_entry proposes = entry_of(1, true, END);
    asks.facts = NOTICERULE_FACT_NO_UNDO;
    proposes.facts = NOTICERULE_FACT_NO_UNDO;
    for (uint32_t index = 0; index < TIMES; index++) {
        CHECK_EQ_U64(test, noticerule_silence(&asks, g_times[index]), index >= 2 ? NOTICERULE_STAY : NOTICERULE_WAIT);
        CHECK_EQ_U64(test, noticerule_silence(&proposes, g_times[index]), NOTICERULE_REFUSED);
    }
}

static void t_without_an_end_and_a_proposal_the_entry_stays(ctest_t *test) {
    noticerule_entry entry = entry_of(0, true, 0);
    for (uint32_t index = 0; index < TIMES; index++) CHECK_EQ_U64(test, noticerule_silence(&entry, g_times[index]), NOTICERULE_STAY);
}

static void t_a_proposal_that_may_not_be_is_refused_at_any_time(ctest_t *test) {
    noticerule_entry no_undo = entry_of(1, false, END);
    noticerule_entry no_end = entry_of(1, true, 0);
    noticerule_entry no_such_choice = entry_of(CHOICES + 1, true, END);
    noticerule_entry waits_for_a_person = entry_of(1, true, END);
    waits_for_a_person.facts = 1;
    for (uint32_t index = 0; index < TIMES; index++) {
        CHECK_EQ_U64(test, noticerule_silence(&no_undo, g_times[index]), NOTICERULE_REFUSED);
        CHECK_EQ_U64(test, noticerule_silence(&no_end, g_times[index]), NOTICERULE_REFUSED);
        CHECK_EQ_U64(test, noticerule_silence(&no_such_choice, g_times[index]), NOTICERULE_REFUSED);
        CHECK_EQ_U64(test, noticerule_silence(&waits_for_a_person, g_times[index]), NOTICERULE_REFUSED);
    }
}

static void expect_ways(ctest_t *test, const noticerule_row *row, bool can_undo, const char *const *expected) {
    noticerule_entry entry = entry_of(0, can_undo, 0);
    for (uint32_t step = 0; step < STEPS; step++) {
        for (uint32_t way = 0; way < WAYS; way++) {
            bool counts = noticerule_counts(row, &entry, (noticerule_step)step, (noticerule_way)way);
            CHECK_EQ_U64(test, counts, expected[step][way] == 'y');
        }
    }
}

static void t_an_agent_never_answers_for_a_person(ctest_t *test) {
    static const char *const own[STEPS] = {"......", ".yy...", ".yyy..", ".yy...", ".yy...", "......"};
    static const char *const own_no_undo[STEPS] = {"......", ".yy...", ".yy...", ".yy...", ".yy...", "......"};
    static const char *const touch[STEPS] = {"......", "..y...", "..y...", "..y...", "..y...", "......"};
    noticerule_row usual = row_of(NOTICERULE_ACTION_ANSWER, 0, NOTICERULE_WAY_OWN);
    noticerule_row strict = row_of(NOTICERULE_ACTION_ANSWER, 0, NOTICERULE_WAY_TOUCH);
    expect_ways(test, &usual, true, own);
    expect_ways(test, &usual, false, own_no_undo);
    expect_ways(test, &strict, true, touch);
    expect_ways(test, &strict, false, touch);
}

static void t_a_row_that_names_no_sign_in_lets_no_answer_count(ctest_t *test) {
    static const char *const nobody[STEPS] = {"......", "......", "......", "......", "......", "......"};
    for (uint32_t answer = 0; answer < WAYS; answer++) {
        noticerule_row row = row_of(NOTICERULE_ACTION_ANSWER, 0, (noticerule_way)answer);
        if (answer != NOTICERULE_WAY_OWN && answer != NOTICERULE_WAY_TOUCH) expect_ways(test, &row, true, nobody);
    }
}

static void t_the_lead_may_not_answer_what_waits_for_a_person(ctest_t *test) {
    noticerule_row row = row_of(NOTICERULE_ACTION_ANSWER, 0, NOTICERULE_WAY_OWN);
    noticerule_entry entry = entry_of(0, true, 0);
    for (uint32_t facts = 0; facts < FACTS; facts++) {
        entry.facts = facts;
        CHECK_EQ_U64(test, noticerule_counts(&row, &entry, NOTICERULE_STEP_LEAD, NOTICERULE_WAY_LEAD), facts % 2 == 0);
        CHECK(test, noticerule_counts(&row, &entry, NOTICERULE_STEP_LEAD, NOTICERULE_WAY_OWN));
    }
}

static void t_the_numbers_never_change(ctest_t *test) {
    CHECK_EQ_U64(test, NOTICERULE_FACT_NO_UNDO * 100 + NOTICERULE_FACT_USERS_HURT * 10 + NOTICERULE_FACT_STANDSTILL, 124);
    CHECK_EQ_U64(test, NOTICERULE_NOW * 100 + NOTICERULE_FOR_YOU * 10 + NOTICERULE_NEWS, 123);
    CHECK_EQ_U64(test, NOTICERULE_STEP_AGENT * 10 + NOTICERULE_STEP_LEAD, 12);
    CHECK_EQ_U64(test, NOTICERULE_STEP_OWNERS * 10 + NOTICERULE_STEP_PERSON, 34);
    CHECK_EQ_U64(test, NOTICERULE_WAY_OWN * 10 + NOTICERULE_WAY_TOUCH, 12);
    CHECK_EQ_U64(test, NOTICERULE_WAY_LEAD * 10 + NOTICERULE_WAY_SILENCE, 34);
}

CTEST_SUITE("noticerule",
            {"a_fact_the_kind_may_not_claim_makes_no_sound", t_a_fact_the_kind_may_not_claim_makes_no_sound},
            {"each_of_the_three_facts_sounds_where_it_is_allowed", t_each_of_the_three_facts_sounds_where_it_is_allowed},
            {"an_unknown_fact_makes_no_sound", t_an_unknown_fact_makes_no_sound},
            {"what_needs_an_action_is_for_you_and_the_rest_is_news", t_what_needs_an_action_is_for_you_and_the_rest_is_news},
            {"silence_never_decides_what_cannot_be_undone", t_silence_never_decides_what_cannot_be_undone},
            {"the_wait_ends_at_exactly_its_second", t_the_wait_ends_at_exactly_its_second},
            {"a_sender_that_contradicts_itself_waits_or_is_refused", t_a_sender_that_contradicts_itself_waits_or_is_refused},
            {"without_an_end_and_a_proposal_the_entry_stays", t_without_an_end_and_a_proposal_the_entry_stays},
            {"a_proposal_that_may_not_be_is_refused_at_any_time", t_a_proposal_that_may_not_be_is_refused_at_any_time},
            {"an_agent_never_answers_for_a_person", t_an_agent_never_answers_for_a_person},
            {"a_row_that_names_no_sign_in_lets_no_answer_count", t_a_row_that_names_no_sign_in_lets_no_answer_count},
            {"the_lead_may_not_answer_what_waits_for_a_person", t_the_lead_may_not_answer_what_waits_for_a_person},
            {"the_numbers_never_change", t_the_numbers_never_change})
