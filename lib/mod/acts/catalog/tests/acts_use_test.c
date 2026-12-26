#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_rules.h"

static const int64_t yes_us = 1798106400000000;
static const int64_t last_us = 1798106400000000 + (int64_t)ACTS_USE_MINUTES * 60 * 1000000 - 1;

static const acts_asked asked = {.subject_digest = {7}, .reference = 5, .whose = 70, .kind = ACTS_NEW_VERSION,
                                 .asking_part = ACTS_PART_APPLICATION};

static acts_accepted fitting(void) {
    return (acts_accepted){.subject_digest = {7}, .until_us = last_us + 1, .act = 1, .reference = 5, .whose = 70, .person = 1,
                           .kind = ACTS_NEW_VERSION, .asking_part = ACTS_PART_APPLICATION, .agreed = 2, .key = 10};
}

static acts_use use_at(const acts_accepted *accepted, int64_t tick_time_us) {
    acts_own_clock clock = {.accepted_seq = 8, .tick_seq = 9, .tick_time_us = tick_time_us};
    return acts_may_use(&asked, accepted, &clock);
}

static void t_a_yes_is_used_only_by_the_question_it_answers(ctest_t *test) {
    acts_accepted accepted = fitting();
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_NOW);
    accepted.reference = 4;
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_NOT_MINE);
    accepted = fitting();
    accepted.asking_part = ACTS_PART_MONEY;
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_NOT_MINE);
}

static void t_a_yes_is_used_only_for_what_was_asked(ctest_t *test) {
    acts_accepted accepted = fitting();
    accepted.whose = 80;
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_OTHER_ACT);
    accepted = fitting();
    accepted.kind = ACTS_DELETE;
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_OTHER_ACT);
    accepted = fitting();
    accepted.subject_digest[ACTS_DIGEST_BYTES - 1] = 1;
    CHECK_EQ_I64(test, use_at(&accepted, yes_us), ACTS_USE_OTHER_ACT);
}

static void t_a_yes_is_used_only_in_its_ten_minutes_by_the_own_clock(ctest_t *test) {
    acts_accepted accepted = fitting();
    CHECK_EQ_I64(test, use_at(&accepted, yes_us - 1), ACTS_USE_TOO_EARLY);
    CHECK_EQ_I64(test, use_at(&accepted, last_us), ACTS_USE_NOW);
    CHECK_EQ_I64(test, use_at(&accepted, last_us + 1), ACTS_USE_TOO_LATE);
    CHECK_EQ_I64(test, use_at(&accepted, INT64_MIN), ACTS_USE_NO_TIME);
    CHECK_EQ_I64(test, use_at(&accepted, -1), ACTS_USE_NO_TIME);
}

static void t_a_yes_waits_for_a_tick_that_came_after_it(ctest_t *test) {
    acts_accepted accepted = fitting();
    acts_own_clock clock = {.accepted_seq = 8, .tick_seq = 7, .tick_time_us = yes_us};
    CHECK_EQ_I64(test, acts_may_use(&asked, &accepted, &clock), ACTS_USE_OLD_CLOCK);
    clock.tick_seq = 8;
    CHECK_EQ_I64(test, acts_may_use(&asked, &accepted, &clock), ACTS_USE_OLD_CLOCK);
    clock.tick_seq = 9;
    CHECK_EQ_I64(test, acts_may_use(&asked, &accepted, &clock), ACTS_USE_NOW);
}

CTEST_SUITE("acts_use", {"a_yes_is_used_only_by_the_question_it_answers", t_a_yes_is_used_only_by_the_question_it_answers},
            {"a_yes_is_used_only_for_what_was_asked", t_a_yes_is_used_only_for_what_was_asked},
            {"a_yes_is_used_only_in_its_ten_minutes_by_the_own_clock", t_a_yes_is_used_only_in_its_ten_minutes_by_the_own_clock},
            {"a_yes_waits_for_a_tick_that_came_after_it", t_a_yes_waits_for_a_tick_that_came_after_it})
