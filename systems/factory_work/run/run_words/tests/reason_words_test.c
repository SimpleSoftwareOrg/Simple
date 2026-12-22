#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_words/run_words.h"

enum { ROOM_BYTES = 256 };

static char room[ROOM_BYTES];
static core_buf_t into;

static core_buf_t *fresh(void) {
    (void)core_buf_init(&into, room, sizeof room);
    return &into;
}

static void t_a_stage_has_its_own_reasons(ctest_t *test) {
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_STOPPED);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "it was stopped");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_WHY_EXIT);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "a program failed");
    run_words_reason(fresh(), UINT8_MAX, UINT8_MAX);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "an unknown reason");
}

static void t_a_verdict_has_words(ctest_t *test) {
    run_words_verdict(fresh(), RUN_PATCH_LINK);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the patch has a symbolic link");
    run_words_verdict(fresh(), UINT8_MAX);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "an unknown reason");
}

static void t_the_agent_is_named_with_its_cause(ctest_t *test) {
    run_words_agent(fresh(), 0, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "");
    run_words_agent(fresh(), RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_STR(test, core_buf_cstr(&into), ", the agent ran out of time (the time limit)");
}

static void t_a_count_has_words_around_it(ctest_t *test) {
    run_words_count(fresh(), "+", UINT64_MAX, " lines");
    CHECK_EQ_STR(test, core_buf_cstr(&into), "+18446744073709551615 lines");
}

CTEST_SUITE("reason_words", {"a_stage_has_its_own_reasons", t_a_stage_has_its_own_reasons}, {"a_verdict_has_words", t_a_verdict_has_words},
            {"the_agent_is_named_with_its_cause", t_the_agent_is_named_with_its_cause}, {"a_count_has_words_around_it", t_a_count_has_words_around_it})
