#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { GONE_WAYS = 2 };

static int64_t gone_due(void) {
    return POSTING_BENCH_START_UTC + WALK_LATER_S;
}

static void gone_right_is_taken(ctest_t *test, int way) {
    const editorial_posting_approver_set right = {.person = APPROVAL_KIT_PERSON};
    const editorial_posting_editor_set role = {.person = APPROVAL_KIT_PERSON};
    if (way == 0) CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_APPROVER_SET, &right, sizeof right), EVSTEP_DONE);
    else CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET, &role, sizeof role), EVSTEP_DONE);
}

static void gone_pass_to(int64_t when) {
    while (walk_clock() < when && walk_now()->call.is_open == 0) walk_pass(when - walk_clock() > 60 ? 60u : 1u);
}

static void t_a_planned_post_of_a_removed_approver_goes_out_once(ctest_t *test) {
    for (int way = 0; way < GONE_WAYS; way++) {
        CHECK(test, walk_play(test, "Z"));
        gone_right_is_taken(test, way);
        gone_pass_to(gone_due() - 60);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        gone_pass_to(gone_due() + 60);
        CHECK(test, walk_now()->call.is_open != 0);
        CHECK(test, walk_act(test, 'l'));
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void gone_day_is_quiet(ctest_t *test) {
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, gone_due())};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_SET, &date, sizeof date), EVSTEP_DONE);
}

static void t_a_quiet_day_holds_it_all_the_same(ctest_t *test) {
    CHECK(test, walk_play(test, "Z"));
    gone_right_is_taken(test, 0);
    gone_day_is_quiet(test);
    gone_pass_to(gone_due() + 60);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

CTEST_SUITE("posting_approver_gone_system",
            {"a_planned_post_of_a_removed_approver_goes_out_once", t_a_planned_post_of_a_removed_approver_goes_out_once},
            {"a_quiet_day_holds_it_all_the_same", t_a_quiet_day_holds_it_all_the_same})
