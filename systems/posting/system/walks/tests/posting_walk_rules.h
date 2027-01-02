#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_RULES_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_RULES_H

#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { WALK_STORY = 64, WALK_FOUND = 24, WALK_NAME = 16, WALK_ROW = 1024 };

typedef struct walk_step {
    char name[WALK_NAME];
    char pub_id[WALK_HEX];
    char row[WALK_ROW];
    uint8_t is_alert;
    uint8_t is_first;
    uint8_t reserved[5];
} walk_step;

typedef struct walk_verdict {
    walk_finding found[WALK_FOUND];
    uint32_t count;
    uint32_t is_played;
    uint32_t is_half_judged;
    uint32_t hushed;
} walk_verdict;

__attribute__((warn_unused_result)) bool walk_says(const char *row, const char *words);
__attribute__((warn_unused_result)) bool walk_is_fair_to_withdraw(const char *row);
__attribute__((warn_unused_result)) bool walk_asks_to_remove_a_wanted_post(const char *row);
__attribute__((warn_unused_result)) const char *walk_what_to_do(const char *row);
__attribute__((warn_unused_result)) bool walk_notice_lasts(const char *row);
__attribute__((warn_unused_result)) bool walk_may_leave_a_notice(void);
__attribute__((warn_unused_result)) bool walk_take_step(ctest_t *test, const walk_step *step);
void walk_take_into(ctest_t *test, const walk_step *step, bool *took);
__attribute__((warn_unused_result)) bool walk_lie(ctest_t *test, const walk_step *step);
void walk_settle(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_take_first(ctest_t *test);
void walk_try_first(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_take_named(ctest_t *test, const char *name);
__attribute__((warn_unused_result)) const walk_verdict *walk_judge(ctest_t *test, const char *story);
__attribute__((warn_unused_result)) const walk_verdict *walk_judge_strict(ctest_t *test, const char *story);
__attribute__((warn_unused_result)) const walk_verdict *walk_judge_from_here(ctest_t *test);
__attribute__((warn_unused_result)) bool walk_is_clean(ctest_t *test, const char *story);
void walk_acts_from(ctest_t *test, const char *start, const char *acts);

#endif
