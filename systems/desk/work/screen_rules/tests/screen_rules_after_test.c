#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/screen_rules/screen_rules.h"

static const uint8_t screen_rules_after_misses[9] = {0u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 255u};

static void t_screen_rules_result_codes_are_one_to_four(ctest_t *test) {
    CHECK_EQ_U64(test, SCREEN_RULES_PASS, 1);
    CHECK_EQ_U64(test, SCREEN_RULES_NEXT_LOCAL, 2);
    CHECK_EQ_U64(test, SCREEN_RULES_ASK_MODEL, 3);
    CHECK_EQ_U64(test, SCREEN_RULES_ANSWER_NO, 4);
}

static void t_screen_rules_after_match_passes(ctest_t *test) {
    CHECK_EQ_U64(test, screen_rules_after(1u, true, 3u), 1);
    CHECK_EQ_U64(test, screen_rules_after(1u, false, 3u), 1);
    CHECK_EQ_U64(test, screen_rules_after(1u, true, 0u), 1);
    CHECK_EQ_U64(test, screen_rules_after(1u, false, 0u), 1);
}

static void t_screen_rules_after_miss_with_next_goes_local(ctest_t *test) {
    for (uint16_t index = 0u; index < 9u; index++) {
        CHECK_EQ_U64(test, screen_rules_after(screen_rules_after_misses[index], true, 0u), 2);
        CHECK_EQ_U64(test, screen_rules_after(screen_rules_after_misses[index], true, 3u), 2);
    }
}

static void t_screen_rules_after_miss_without_next_asks_model(ctest_t *test) {
    for (uint16_t index = 0u; index < 9u; index++) {
        CHECK_EQ_U64(test, screen_rules_after(screen_rules_after_misses[index], false, 1u), 3);
        CHECK_EQ_U64(test, screen_rules_after(screen_rules_after_misses[index], false, 8u), 3);
    }
}

static void t_screen_rules_after_miss_without_question_answers_no(ctest_t *test) {
    for (uint16_t index = 0u; index < 9u; index++) {
        CHECK_EQ_U64(test, screen_rules_after(screen_rules_after_misses[index], false, 0u), 4);
    }
}

CTEST_SUITE("screen_rules_after",
    {"screen_rules_result_codes_are_one_to_four", t_screen_rules_result_codes_are_one_to_four},
    {"screen_rules_after_match_passes", t_screen_rules_after_match_passes},
    {"screen_rules_after_miss_with_next_goes_local", t_screen_rules_after_miss_with_next_goes_local},
    {"screen_rules_after_miss_without_next_asks_model", t_screen_rules_after_miss_without_next_asks_model},
    {"screen_rules_after_miss_without_question_answers_no",
     t_screen_rules_after_miss_without_question_answers_no})
