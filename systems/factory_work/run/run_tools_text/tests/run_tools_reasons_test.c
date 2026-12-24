#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_names/run_names.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "systems/factory_work/run/run_words/run_words.h"

enum { ROOM_BYTES = 256 };

static bool tools_know(uint8_t stage, uint32_t reason) {
    return strstr(run_tools_reason_word(stage, reason & UINT8_MAX), "unknown") == NULL;
}

static bool screen_knows(uint8_t stage, uint32_t reason) {
    static char room[ROOM_BYTES];
    core_buf_t into;
    (void)core_buf_init(&into, room, sizeof room);
    run_words_reason(&into, stage, reason & UINT8_MAX);
    return !core_buf_overflow(&into) && core_buf_len(&into) > 0u && strstr(core_buf_cstr(&into), "unknown") == NULL;
}

static uint32_t without_words(uint8_t stage, uint32_t count) {
    uint32_t missing = 0;
    for (uint32_t reason = 1; reason < count; reason++) {
        missing += tools_know(stage, reason) ? 0u : 1u;
        missing += screen_knows(stage, reason) ? 0u : 1u;
    }
    return missing;
}

static void t_every_reason_has_words_in_both_lists(ctest_t *test) {
    CHECK_EQ_U64(test, without_words(RUN_STAGE_BRIEF, RUN_BRIEF_WHYS), 0u);
    CHECK_EQ_U64(test, without_words(RUN_STAGE_CLONE, RUN_CLONE_WHYS), 0u);
    CHECK_EQ_U64(test, without_words(RUN_STAGE_RUN, RUN_WHY_DIFFERENT), 0u);
    CHECK_EQ_U64(test, without_words(RUN_STAGE_HARVEST, RUN_PATCH_WHYS), 0u);
    CHECK_EQ_U64(test, without_words(RUN_STAGE_PUBLISH, RUN_WHYS), 0u);
    CHECK_EQ_U64(test, without_words(RUN_STAGE_DISCARD, RUN_WHY_DIFFERENT), 0u);
}

static void t_a_reason_after_the_last_is_unknown_in_both(ctest_t *test) {
    CHECK(test, !tools_know(RUN_STAGE_BRIEF, RUN_BRIEF_WHYS) && !screen_knows(RUN_STAGE_BRIEF, RUN_BRIEF_WHYS));
    CHECK(test, !tools_know(RUN_STAGE_CLONE, RUN_CLONE_WHYS) && !screen_knows(RUN_STAGE_CLONE, RUN_CLONE_WHYS));
    CHECK(test, !tools_know(RUN_STAGE_HARVEST, RUN_PATCH_WHYS) && !screen_knows(RUN_STAGE_HARVEST, RUN_PATCH_WHYS));
    CHECK(test, !tools_know(RUN_STAGE_PUBLISH, RUN_WHYS) && !screen_knows(RUN_STAGE_PUBLISH, RUN_WHYS));
}

static void t_a_follow_up_that_fails_in_the_clone_says_why(ctest_t *test) {
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_STORE),
                 "the patch of the earlier run is no longer stored as it was, start the issue again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_CONTENT),
                 "the patch of the earlier run breaks a rule of today, start the issue again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_DIFFERENT),
                 "the earlier patch did not come out the same, start the issue again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_CLONE, RUN_CLONE_WHY_PIECES),
                 "the comparison with the earlier patch was cut short, try again");
}

CTEST_SUITE("run_tools_reasons",
            {"every_reason_has_words_in_both_lists", t_every_reason_has_words_in_both_lists},
            {"a_reason_after_the_last_is_unknown_in_both", t_a_reason_after_the_last_is_unknown_in_both},
            {"a_follow_up_that_fails_in_the_clone_says_why", t_a_follow_up_that_fails_in_the_clone_says_why})
