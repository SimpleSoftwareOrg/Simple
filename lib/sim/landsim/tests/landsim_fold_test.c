#include "ctest/ctest.h"
#include "lib/sim/landsim/landsim.h"

enum { CHECK_THREE = 3, TREE = 5, BUILDS = 12 };

static landsim_state g_state;

static bool fold_fact(landline_fact fact) {
    const landsim_record record = {.kind = LANDSIM_FACT, .fact = fact, .red_trees = {TREE}};
    return landsim_fold(&g_state, &record);
}

static bool fold_run(landsim_kind kind, uint32_t number, uint32_t machine, landbook_said said) {
    const landsim_record record = {.kind = kind, .run = {.key = {TREE, CHECK_THREE}, .number = number, .machine = machine, .said = said}};
    return landsim_fold(&g_state, &record);
}

static bool open_line(void) {
    g_state = (landsim_state){.newest = 0};
    return fold_fact((landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = 1}) && fold_fact((landline_fact){.kind = LANDLINE_JOINED, .seat = 1});
}

static bool fold_red_build(uint32_t number) {
    const landline_fact started = {.kind = LANDLINE_BUILD_STARTED, .build = number, .depth = 1, .digest = landline_digest(&g_state.line, 1)};
    const landline_fact ended = {.kind = LANDLINE_BUILD_ENDED, .build = number, .how = LANDLINE_DONE, .reds = 1, .named_reds = {CHECK_THREE}};
    return fold_fact(started) && g_state.is_busy[0] && fold_fact(ended) && !g_state.is_busy[0];
}

static landbook_seen look(void) {
    const landbook_key key = {TREE, CHECK_THREE};
    return landbook_look(g_state.book, LANDSIM_ROWS, &key);
}

static void t_builds_leave_the_last_place_to_a_run(ctest_t *test) {
    CHECK(test, open_line());
    for (uint32_t number = 1; number <= BUILDS; number++) CHECK(test, fold_red_build(number));
    CHECK_EQ_U64(test, look().reds, LANDBOOK_REDS - 1);
    CHECK_EQ_U64(test, look().red_machines, 1);
    CHECK(test, fold_run(LANDSIM_RUN_ASKED, BUILDS + 1, 1, LANDBOOK_MACHINE_FAILED));
    CHECK(test, fold_run(LANDSIM_RUN_ANSWERED, BUILDS + 1, 1, LANDBOOK_RED));
    CHECK_EQ_U64(test, look().reds, LANDBOOK_REDS);
    CHECK_EQ_U64(test, look().red_machines, 2);
}

static void t_an_answer_nobody_asked_for_is_refused(ctest_t *test) {
    CHECK(test, open_line());
    CHECK(test, !fold_run(LANDSIM_RUN_ANSWERED, 0, 1, LANDBOOK_RED));
    CHECK(test, fold_run(LANDSIM_RUN_ASKED, 1, 1, LANDBOOK_MACHINE_FAILED));
    CHECK(test, !fold_run(LANDSIM_RUN_ANSWERED, 2, 1, LANDBOOK_RED));
    CHECK(test, fold_run(LANDSIM_RUN_ANSWERED, 1, 1, LANDBOOK_RED));
    CHECK(test, !fold_run(LANDSIM_RUN_ANSWERED, 1, 1, LANDBOOK_RED));
    CHECK(test, !fold_run(LANDSIM_NO_RECORD, 2, 1, LANDBOOK_RED));
    CHECK(test, !fold_run(LANDSIM_RUN_ASKED, 2, LANDWORLD_MACHINES, LANDBOOK_RED));
    CHECK_EQ_U64(test, look().reds, 1);
}

static void t_a_void_run_and_a_failed_machine_say_nothing(ctest_t *test) {
    CHECK(test, open_line());
    CHECK(test, fold_run(LANDSIM_RUN_ASKED, 1, 0, LANDBOOK_MACHINE_FAILED) && g_state.is_busy[0]);
    CHECK(test, fold_run(LANDSIM_RUN_ANSWERED, 1, 0, LANDBOOK_MACHINE_FAILED) && !g_state.is_busy[0]);
    CHECK_EQ_U64(test, look().reds, 0);
    CHECK(test, !look().green);
}

CTEST_SUITE("landsim_fold",
            {"builds_leave_the_last_place_to_a_run", t_builds_leave_the_last_place_to_a_run},
            {"an_answer_nobody_asked_for_is_refused", t_an_answer_nobody_asked_for_is_refused},
            {"a_void_run_and_a_failed_machine_say_nothing", t_a_void_run_and_a_failed_machine_say_nothing})
