#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landslow/landslow.h"
#include "lib/ds/landslow/tests/landslow_kit.h"

enum { FULL_STACK = LANDSLOW_STEPS - 1, MOST_QUESTIONS = 8 };

static void same(ctest_t *test, landslow_answer answer, landslow_answer wanted) {
    CHECK_EQ_U64(test, answer.kind, wanted.kind);
    CHECK_EQ_U64(test, answer.step, wanted.step);
    CHECK_EQ_U64(test, answer.with_s, wanted.with_s);
    CHECK_EQ_U64(test, answer.before_s, wanted.before_s);
    CHECK_EQ_U64(test, answer.alone_s, wanted.alone_s);
}

static void ends(ctest_t *test, const landslow_kit_world *world, landslow_answer wanted, const char *asked) {
    landslow_kit_result result = landslow_kit_ask(world);
    same(test, result.answer, wanted);
    CHECK_EQ_STR(test, result.asked, asked);
}

static landslow_answer set_aside(uint32_t step) {
    return (landslow_answer){LANDSLOW_SET_ASIDE, step, LANDSLOW_KIT_LATE_S, LANDSLOW_KIT_STACK_S + step - 1u, LANDSLOW_KIT_LATE_S};
}

static landslow_answer only(landslow_kind kind, uint32_t step) {
    return (landslow_answer){.kind = kind, .step = step};
}

static landslow_kit_world late_from(uint32_t first) {
    landslow_kit_world world = {.count = LANDSLOW_STEPS};
    for (uint32_t step = first; step < LANDSLOW_STEPS; step++) world.step_late[step] = true;
    return world;
}

static void t_a_slow_change_is_found_in_a_stack_of_16(ctest_t *test) {
    static const char *const asked[LANDSLOW_STEPS] = {
        "",
        "G G 0 8 4 2 1 1a",
        "G G 0 8 4 2 1 2a",
        "G G 0 8 4 2 3 3a",
        "G G 0 8 4 2 3 4a",
        "G G 0 8 4 6 5 5a",
        "G G 0 8 4 6 5 6a",
        "G G 0 8 4 6 7 7a",
        "G G 0 8 4 6 7 8a",
        "G G 0 8 C A 9 9a",
        "G G 0 8 C A 9 Aa",
        "G G 0 8 C A B Ba",
        "G G 0 8 C A B Ca",
        "G G 0 8 C E D Da",
        "G G 0 8 C E D Ea",
        "G G 0 8 C E F Fa",
        "G G 0 8 C E F Ga",
    };
    for (uint32_t step = 1; step <= FULL_STACK; step++) {
        landslow_kit_world world = landslow_kit_slow(FULL_STACK, step, 0);
        ends(test, &world, set_aside(step), asked[step]);
    }
}

static void t_one_late_answer_blames_nobody(ctest_t *test) {
    landslow_question question = {.count = 5, .steps = {[4] = {.late = 1}}};
    same(test, landslow_next(&question), only(LANDSLOW_ASK_ELSEWHERE, 4));
    question.steps[4].in_time = true;
    same(test, landslow_next(&question), only(LANDSLOW_IN_TIME, 0));
    question.steps[4] = (landslow_seen){.late = 2};
    same(test, landslow_next(&question), only(LANDSLOW_ASK_STEP, 0));
    question.steps[4] = (landslow_seen){.late = 7, .in_time = true};
    same(test, landslow_next(&question), only(LANDSLOW_IN_TIME, 0));
}

static void t_a_slow_latest_blames_nobody(ctest_t *test) {
    landslow_kit_world world = late_from(0);
    for (uint32_t step = 0; step < LANDSLOW_STEPS; step++) world.alone_late[step] = true;
    ends(test, &world, only(LANDSLOW_LATEST_SLOW, 0), "G G 0 ");
}

static void t_latest_alone_is_asked_twice(ctest_t *test) {
    static const landslow_kit_world late = {.count = 1, .step_late = {true}};
    static const landslow_kit_world in_time = {.count = 1};
    ends(test, &late, only(LANDSLOW_LATEST_SLOW, 0), "0 0 ");
    ends(test, &in_time, only(LANDSLOW_IN_TIME, 0), "0 ");
}

static void t_a_short_stack(ctest_t *test) {
    landslow_kit_world world = landslow_kit_slow(1, 1, 0);
    ends(test, &world, set_aside(1), "1 1 0 1a");
    world = landslow_kit_slow(2, 2, 0);
    ends(test, &world, set_aside(2), "2 2 0 1 2a");
    world = landslow_kit_slow(4, 3, 0);
    ends(test, &world, set_aside(3), "4 4 0 2 3 3a");
}

static void t_two_slow_changes_are_found_one_after_the_other(ctest_t *test) {
    landslow_kit_world world = landslow_kit_slow(FULL_STACK, 5, 11);
    ends(test, &world, set_aside(5), "G G 0 8 4 6 5 5a");
    world = landslow_kit_slow(FULL_STACK - 1, 10, 0);
    ends(test, &world, set_aside(10), "F F 0 7 B 9 A Aa");
}

static void t_slow_only_together(ctest_t *test) {
    landslow_kit_world world = late_from(7);
    ends(test, &world, (landslow_answer){LANDSLOW_TOGETHER, 7, 900, 406, 307}, "G G 0 8 4 6 7 7a");
}

static void t_one_slow_machine_calls_nobody_slow(ctest_t *test) {
    landslow_kit_world world = landslow_kit_slow(FULL_STACK, 2, 0);
    world.step_late[1] = true;
    ends(test, &world, (landslow_answer){LANDSLOW_TOGETHER, 1, 900, 400, 301}, "G G 0 8 4 2 1 1a");
}

static void t_the_times_go_to_the_author(ctest_t *test) {
    landslow_question question = {.count = 2, .steps = {{0, 400, true}, {2, 900, false}}, .alone = {1, 777, false}, .alone_step = 1};
    landslow_kit_world world = landslow_kit_slow(FULL_STACK, 5, 0);
    same(test, landslow_next(&question), (landslow_answer){LANDSLOW_SET_ASIDE, 1, 900, 400, 777});
    same(test, landslow_kit_ask(&world).answer, (landslow_answer){LANDSLOW_SET_ASIDE, 5, 900, 404, 900});
    world = landslow_kit_slow(FULL_STACK, 0, 0);
    ends(test, &world, only(LANDSLOW_IN_TIME, 0), "G ");
}

static void t_figures_of_another_change_alone_do_not_count(ctest_t *test) {
    landslow_question question = {.count = 3, .steps = {{.in_time = true}, {.in_time = true}, {.late = 2}}, .alone = {.late = 1}, .alone_step = 1};
    same(test, landslow_next(&question), only(LANDSLOW_ASK_ALONE, 2));
    question.alone_step = 2;
    same(test, landslow_next(&question), only(LANDSLOW_SET_ASIDE, 2));
}

static void t_what_is_no_question_gets_no_answer(ctest_t *test) {
    landslow_question question = {0};
    same(test, landslow_next(&question), only(LANDSLOW_NO_QUESTION, 0));
    for (uint32_t step = 0; step < LANDSLOW_STEPS; step++) question.steps[step].late = 2;
    question.count = LANDSLOW_STEPS + 1;
    same(test, landslow_next(&question), only(LANDSLOW_NO_QUESTION, 0));
    question = (landslow_question){.count = 3, .steps = {{.late = 2}}};
    same(test, landslow_next(&question), only(LANDSLOW_NO_QUESTION, 0));
}

static uint32_t most_questions(ctest_t *test, uint32_t changes) {
    uint32_t most = 0;
    for (uint32_t step = 1; step <= changes; step++) {
        landslow_kit_world world = landslow_kit_slow(changes, step, 0);
        landslow_kit_result result = landslow_kit_ask(&world);
        same(test, result.answer, set_aside(step));
        if (result.questions > most) most = result.questions;
    }
    return most;
}

static void t_never_more_than_8_questions(ctest_t *test) {
    static const uint32_t wanted[LANDSLOW_STEPS] = {0, 4, 5, 6, 6, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, MOST_QUESTIONS};
    for (uint32_t changes = 1; changes <= FULL_STACK; changes++) CHECK_EQ_U64(test, most_questions(test, changes), wanted[changes]);
}

CTEST_SUITE("landslow",
            {"a_slow_change_is_found_in_a_stack_of_16", t_a_slow_change_is_found_in_a_stack_of_16},
            {"one_late_answer_blames_nobody", t_one_late_answer_blames_nobody},
            {"a_slow_latest_blames_nobody", t_a_slow_latest_blames_nobody},
            {"latest_alone_is_asked_twice", t_latest_alone_is_asked_twice},
            {"a_short_stack", t_a_short_stack},
            {"two_slow_changes_are_found_one_after_the_other", t_two_slow_changes_are_found_one_after_the_other},
            {"slow_only_together", t_slow_only_together},
            {"one_slow_machine_calls_nobody_slow", t_one_slow_machine_calls_nobody_slow},
            {"the_times_go_to_the_author", t_the_times_go_to_the_author},
            {"figures_of_another_change_alone_do_not_count", t_figures_of_another_change_alone_do_not_count},
            {"what_is_no_question_gets_no_answer", t_what_is_no_question_gets_no_answer},
            {"never_more_than_8_questions", t_never_more_than_8_questions})
