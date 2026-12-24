#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

static const char goes_on[] = "Goes on from run 990.";

enum { PARENT = 990, NO_WAY_OUT = 69, HOUR_FULL = 75, WORDS_BYTES = 1024 };

static const char ready_empty[] = "Publish is off: the patch is empty. Retry starts the issue again, Discard removes the files of this run.";
static const char ready_no_way[] = "The agent did not start: its way out does not answer. Run \"mvp.sh start\": it starts only what has stopped, "
                                   "other runs go on. Then press Retry. Discard removes the files of this run.";
static const char ready_hour[] = "The agent did not start: the hour's requests are used up, try again in an hour. "
                                 "Then press Retry. Discard removes the files of this run.";
static char room[WORDS_BYTES];

static bool why_is(int32_t exit_code, uint8_t cause, uint8_t verdict, const char *want) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = RUN_AGENT_FAILED;
    row->cause = cause;
    row->exit_code = exit_code;
    row->verdict = verdict;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_an_agent_without_its_way_out_says_what_to_do(ctest_t *test) {
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_no_way));
}

static void t_an_agent_after_a_full_hour_says_when_to_try_again(ctest_t *test) {
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_hour));
    CHECK(test, why_is(HOUR_FULL - 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL + 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ""));
}

static void t_any_other_end_keeps_its_words(ctest_t *test) {
    CHECK(test, why_is(NO_WAY_OUT - 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT + 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ""));
}

static bool parent_is_said(uint8_t phase, uint64_t parent, bool wanted) {
    core_buf_t text;
    look_kit_open(phase)->parent = parent;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && (strstr(core_buf_cstr(&text), goes_on) != NULL) == wanted;
}

static void t_a_follow_up_at_work_names_its_parent(ctest_t *test) {
    CHECK(test, parent_is_said(RUN_PHASE_PREPARING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_RUNNING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_HARVESTING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_READY, PARENT, false));
    CHECK(test, parent_is_said(RUN_PHASE_RUNNING, 0, false));
}

CTEST_SUITE("run_why",
            {"a_follow_up_at_work_names_its_parent", t_a_follow_up_at_work_names_its_parent},
            {"an_agent_without_its_way_out_says_what_to_do", t_an_agent_without_its_way_out_says_what_to_do},
            {"an_agent_after_a_full_hour_says_when_to_try_again", t_an_agent_after_a_full_hour_says_when_to_try_again},
            {"any_other_end_keeps_its_words", t_any_other_end_keeps_its_words})
