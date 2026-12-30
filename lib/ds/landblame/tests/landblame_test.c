#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landblame/landblame.h"
#include "lib/ds/landblame/tests/landblame_kit.h"

enum { RED = KIT_ALWAYS };

static void ends(ctest_t *test, const kit_world *world, landblame_answer wanted, const char *runs_asked) {
    simrng_t random;
    kit_result result;
    simrng_seed(&random, 1);
    result = landblame_kit_ask(world, &random);
    CHECK_EQ_U64(test, result.answer.kind, wanted.kind);
    CHECK_EQ_U64(test, result.answer.step, wanted.step);
    CHECK_EQ_STR(test, result.runs_asked, runs_asked);
}

static landblame_question one_change(landblame_seen main_alone, landblame_seen full) {
    return (landblame_question){.steps = {main_alone, full}, .count = 2, .machines = 3, .needed_reds = 3};
}

static void answers(ctest_t *test, const landblame_question *question, landblame_answer wanted) {
    landblame_answer answer = landblame_next(question);
    CHECK_EQ_U64(test, answer.kind, wanted.kind);
    CHECK_EQ_U64(test, answer.step, wanted.step);
    CHECK(test, answer.other_machine == wanted.other_machine);
}

static void t_a_green_full_stack_is_unsteady(ctest_t *test) {
    static const kit_world world = {.count = 5, .machines = 2, .needed_reds = 3, .step_red = {RED, RED, RED, RED, 0}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_UNSTEADY, .step = 0}, "4 ");
}

static void t_a_broken_main_blames_no_change(ctest_t *test) {
    static const kit_world world = {.count = 5, .machines = 2, .needed_reds = 3, .step_red = {RED, RED, RED, RED, RED}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_MAIN, .step = 0}, "4 4 4 0 0 0 ");
}

static void t_one_guilty_change_is_found_and_tried_alone(ctest_t *test) {
    static const kit_world world = {.count = 5, .machines = 2, .needed_reds = 3, .step_red = {0, 0, 0, RED, RED}, .alone_red = {0, 0, 0, RED}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_CHANGE, .step = 3}, "4 4 4 0 2 3 3 3 3a3a3a");
}

static void t_the_first_change_needs_no_run_alone(ctest_t *test) {
    static const kit_world world = {.count = 5, .machines = 2, .needed_reds = 3, .step_red = {0, RED, RED, RED, RED}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_CHANGE, .step = 1}, "4 4 4 0 2 2 2 1 1 1 ");
}

static void t_two_changes_red_only_together_name_both(ctest_t *test) {
    static const kit_world world = {.count = 5, .machines = 2, .needed_reds = 3, .step_red = {0, 0, 0, RED, RED}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_TOGETHER, .step = 3}, "4 4 4 0 2 3 3 3 3a");
}

static void t_a_full_stack_of_16_changes_needs_7_trees(ctest_t *test) {
    static const kit_world world = {.count = 17, .machines = 2, .needed_reds = 3, .step_red = {[16] = RED}, .alone_red = {[16] = RED}};
    ends(test, &world, (landblame_answer){.kind = LANDBLAME_CHANGE, .step = 16}, "G G G 0 8 C E F GaGaGa");
}

static void t_main_alone_is_judged_too(ctest_t *test) {
    static const kit_world red = {.count = 1, .machines = 2, .needed_reds = 3, .step_red = {RED}};
    static const kit_world green = {.count = 1, .machines = 2, .needed_reds = 3};
    ends(test, &red, (landblame_answer){.kind = LANDBLAME_MAIN, .step = 0}, "0 0 0 ");
    ends(test, &green, (landblame_answer){.kind = LANDBLAME_UNSTEADY, .step = 0}, "0 ");
}

static void t_one_red_blames_nobody(ctest_t *test) {
    landblame_seen green = {.green = true};
    landblame_question question = one_change(green, (landblame_seen){1, 1, false});
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, false});
    question = one_change(green, (landblame_seen){2, 2, false});
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, false});
    question = one_change(green, (landblame_seen){3, 2, false});
    answers(test, &question, (landblame_answer){LANDBLAME_CHANGE, 1, false});
    question = one_change((landblame_seen){1, 1, false}, (landblame_seen){3, 2, false});
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 0, false});
}

static void t_eight_needed_reds_are_asked_for(ctest_t *test) {
    landblame_question question = one_change((landblame_seen){.green = true}, (landblame_seen){7, 2, false});
    question.needed_reds = 8;
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, false});
    question.steps[1].green = true;
    answers(test, &question, (landblame_answer){LANDBLAME_UNSTEADY, 0, false});
    question.steps[1] = (landblame_seen){8, 2, false};
    answers(test, &question, (landblame_answer){LANDBLAME_CHANGE, 1, false});
}

static void t_a_green_after_enough_reds_is_unsteady(ctest_t *test) {
    landblame_question question = one_change((landblame_seen){.green = true}, (landblame_seen){8, 3, true});
    answers(test, &question, (landblame_answer){LANDBLAME_UNSTEADY, 0, false});
}

static void t_three_reds_of_one_machine_ask_for_another_machine(ctest_t *test) {
    landblame_question question = one_change((landblame_seen){.green = true}, (landblame_seen){3, 1, false});
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, true});
    question.machines = 2;
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, true});
    question.machines = 1;
    answers(test, &question, (landblame_answer){LANDBLAME_CHANGE, 1, false});
}

static void t_the_last_needed_red_comes_from_another_machine(ctest_t *test) {
    landblame_question question = one_change((landblame_seen){.green = true}, (landblame_seen){2, 1, false});
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, true});
    question.needed_reds = 4;
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_STEP, 1, false});
}

static void t_figures_of_another_change_alone_do_not_count(ctest_t *test) {
    landblame_seen green = {.green = true};
    landblame_seen red = {3, 2, false};
    landblame_question question = {.steps = {green, green, red}, .count = 3, .alone = red, .alone_step = 1, .machines = 2, .needed_reds = 3};
    answers(test, &question, (landblame_answer){LANDBLAME_RUN_ALONE, 2, false});
    question.alone_step = 2;
    answers(test, &question, (landblame_answer){LANDBLAME_CHANGE, 2, false});
}

static void t_what_is_no_question_gets_no_verdict(ctest_t *test) {
    landblame_question good = one_change((landblame_seen){.green = true}, (landblame_seen){8, 2, false});
    landblame_question bad = good;
    bad.count = 0;
    answers(test, &bad, (landblame_answer){LANDBLAME_NO_QUESTION, 0, false});
    bad.count = LANDBLAME_STEPS + 1;
    answers(test, &bad, (landblame_answer){LANDBLAME_NO_QUESTION, 0, false});
    bad = good;
    bad.machines = 0;
    answers(test, &bad, (landblame_answer){LANDBLAME_NO_QUESTION, 0, false});
    bad = good;
    bad.needed_reds = 2;
    answers(test, &bad, (landblame_answer){LANDBLAME_NO_QUESTION, 0, false});
    bad.needed_reds = 9;
    answers(test, &bad, (landblame_answer){LANDBLAME_NO_QUESTION, 0, false});
}

CTEST_SUITE("landblame",
            {"a_green_full_stack_is_unsteady", t_a_green_full_stack_is_unsteady},
            {"a_broken_main_blames_no_change", t_a_broken_main_blames_no_change},
            {"one_guilty_change_is_found_and_tried_alone", t_one_guilty_change_is_found_and_tried_alone},
            {"the_first_change_needs_no_run_alone", t_the_first_change_needs_no_run_alone},
            {"two_changes_red_only_together_name_both", t_two_changes_red_only_together_name_both},
            {"a_full_stack_of_16_changes_needs_7_trees", t_a_full_stack_of_16_changes_needs_7_trees},
            {"main_alone_is_judged_too", t_main_alone_is_judged_too},
            {"one_red_blames_nobody", t_one_red_blames_nobody},
            {"eight_needed_reds_are_asked_for", t_eight_needed_reds_are_asked_for},
            {"a_green_after_enough_reds_is_unsteady", t_a_green_after_enough_reds_is_unsteady},
            {"three_reds_of_one_machine_ask_for_another_machine", t_three_reds_of_one_machine_ask_for_another_machine},
            {"the_last_needed_red_comes_from_another_machine", t_the_last_needed_red_comes_from_another_machine},
            {"figures_of_another_change_alone_do_not_count", t_figures_of_another_change_alone_do_not_count},
            {"what_is_no_question_gets_no_verdict", t_what_is_no_question_gets_no_verdict})
