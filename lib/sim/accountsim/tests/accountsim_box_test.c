#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/sim/accountsim/tests/accountsim_kit.h"
#include "lib/sim/boxsim/boxsim.h"

static accountsim_kit g_kit;
static boxsim g_boxes;

static bool box_started(void *context, uint64_t name) {
    (void)context;
    (void)name;
    return true;
}

static void box_ended(void *context, uint64_t name, const boxsim_end *end) {
    (void)context;
    if (end->cause == BOXSIM_EXIT) (void)accountsim_box_ended(&g_kit.sim, name & UINT32_MAX, g_boxes.now_ms);
}

static void run_in_a_box(accountsim_kit *kit, const accountsim_news *news) {
    const boxsim_limits limits = {.memory_bytes = 1000, .disk_bytes = 1000};
    (void)kit;
    if (news->word == ACCOUNTSIM_WANTS_A_BOX) (void)boxsim_start(&g_boxes, news->session, &limits, news->box);
}

static uint64_t next_of_both(void) {
    uint64_t box_ms = boxsim_next_ms(&g_boxes);
    uint64_t session_ms = accountsim_next_ms(&g_kit.sim);
    return box_ms < session_ms ? box_ms : session_ms;
}

static const boxsim_hooks_ops box_hooks_ops = {.started = box_started, .ended = box_ended};
static const accountsim_kit_ops box_kit_ops = {.answer = run_in_a_box};

static void begin(uint32_t sessions) {
    static const machinesim_profile profile = {.cores_milli = 1000, .speed_permille = 1000, .disk_ops = 1, .network_bytes = 1};
    static const boxsim_script script = {.steps = {{.work = {1000}, .most = {1000}}}, .step_count = 1, .start_ms = 100};
    const boxsim_hooks hooks = {NULL, &box_hooks_ops};
    accountsim_kit_lay(&g_kit, 1);
    g_kit.turns[0] = (accountsim_turn){.think_ms = 500, .box = &script};
    g_kit.ops = &box_kit_ops;
    (void)accountsim_kit_open(&g_kit, 1, 0);
    (void)boxsim_init(&g_boxes, &profile, &hooks, 0);
    for (uint32_t session = 0; session < sessions; session++) (void)accountsim_kit_start(&g_kit, session, 0);
}

static void run(void) {
    for (uint64_t now_ms = next_of_both(); now_ms != ACCOUNTSIM_NEVER; now_ms = next_of_both()) {
        boxsim_advance(&g_boxes, now_ms);
        accountsim_advance(&g_kit.sim, now_ms);
    }
}

static void t_a_command_runs_in_a_box(ctest_t *test) {
    begin(1);
    run();
    CHECK_EQ_U64(test, g_kit.told, 2);
    CHECK_EQ_U64(test, g_kit.news[0].word, ACCOUNTSIM_WANTS_A_BOX);
    CHECK_EQ_U64(test, g_kit.news[0].at_ms, 500);
    CHECK_EQ_U64(test, g_kit.news[1].word, ACCOUNTSIM_DONE);
    CHECK_EQ_U64(test, g_kit.news[1].at_ms, 1600);
}

static void t_two_boxes_on_one_core_take_twice_as_long(ctest_t *test) {
    begin(2);
    run();
    CHECK_EQ_U64(test, g_kit.told, 4);
    CHECK_EQ_U64(test, g_kit.news[3].word, ACCOUNTSIM_DONE);
    CHECK_EQ_U64(test, g_kit.news[2].at_ms, 2600);
    CHECK_EQ_U64(test, g_kit.news[3].at_ms, 2600);
}

static void t_a_box_that_ended_too_late_is_not_heard(ctest_t *test) {
    begin(1);
    CHECK(test, !accountsim_box_ended(&g_kit.sim, 0, 0));
    accountsim_advance(&g_kit.sim, 500);
    CHECK_EQ_U64(test, accountsim_state_of(&g_kit.sim, 0), ACCOUNTSIM_IN_A_BOX);
    CHECK_EQ_U64(test, accountsim_next_ms(&g_kit.sim), ACCOUNTSIM_NEVER);
    CHECK(test, accountsim_stop(&g_kit.sim, 0));
    CHECK(test, !accountsim_box_ended(&g_kit.sim, 0, 600));
    CHECK(test, !accountsim_box_ended(&g_kit.sim, ACCOUNTSIM_SESSIONS, 600));
}

CTEST_SUITE("accountsim_box",
            {"a_command_runs_in_a_box", t_a_command_runs_in_a_box},
            {"two_boxes_on_one_core_take_twice_as_long", t_two_boxes_on_one_core_take_twice_as_long},
            {"a_box_that_ended_too_late_is_not_heard", t_a_box_that_ended_too_late_is_not_heard})
