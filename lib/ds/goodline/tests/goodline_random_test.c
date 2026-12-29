#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"
#include "lib/ds/landblame/landblame.h"
#include "lib/sim/simrng/simrng.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, CHECK_TWO = GOODLINE_KIT_OTHER };
enum { ROWS = 1000, SEED = 1197, MACHINES = 2, NEEDED_REDS = 3, RUNS = 64 };
enum { FIRST_FAULT = 2, FAULT_BELOW = 60, REPAIR_AFTER = 20, END_AFTER = 20, AT_ONCE = 4, ROUNDS = 1000, WRONG_ONE_IN = 4, ANY_LANDING = 1024 };
enum { BY_HAND_ONE_IN = 8, FARTHEST_JUMP = 5, SIGN = 9 };

typedef struct goodline_row {
    uint32_t fault;
    uint32_t repair;
    uint32_t second_fault;
    uint32_t last;
    uint32_t marked;
    bool passed;
    bool has_wrong_answers;
    bool has_moves;
    bool has_false_step;
    uint32_t wrong;
} goodline_row;

static goodline g_line;
static bool g_was_wrong[ANY_LANDING];

static bool is_red(const goodline_row *row, uint32_t landing) {
    if (row->second_fault != 0 && landing >= row->second_fault) return true;
    return landing >= row->fault && (row->repair == 0 || landing < row->repair);
}

static bool is_red_alone(const goodline_row *row, uint32_t landing) {
    return landing == row->fault || (row->second_fault != 0 && landing == row->second_fault);
}

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static void enter_run(landblame_seen *seen, bool red) {
    if (!red) {
        seen->green = true;
        return;
    }
    seen->reds++;
    if (seen->red_machines < MACHINES) seen->red_machines++;
}

static landblame_answer ask(const goodline_row *row, const goodline_span *span) {
    landblame_question question = {.count = span->count, .machines = MACHINES, .needed_reds = NEEDED_REDS};
    landblame_answer answer = landblame_next(&question);
    for (uint32_t run = 0; run < RUNS && answer.kind < LANDBLAME_CHANGE; run++) {
        bool alone = answer.kind == LANDBLAME_RUN_ALONE;
        bool red = alone ? is_red_alone(row, span->landings[answer.step]) : is_red(row, span->landings[answer.step]);
        if (alone) question.alone_step = answer.step;
        enter_run(alone ? &question.alone : &question.steps[answer.step], red);
        answer = landblame_next(&question);
    }
    return answer;
}

static bool has_false_step(const goodline_span *span) {
    for (uint32_t step = 1; step < span->count; step++) {
        if (goodline_find(&g_line, span->landings[step]) == 0) return true;
    }
    return false;
}

static void blame(goodline_row *row, simrng_t *random) {
    goodline_span span = goodline_span_of(&g_line, CHECK_ONE);
    landblame_answer answer;
    if (span.count == 0) return;
    if (has_false_step(&span)) row->has_false_step = true;
    answer = ask(row, &span);
    if (answer.kind != LANDBLAME_CHANGE) return;
    (void)goodline_kit_mark(&g_line, CHECK_ONE, span.landings[answer.step]);
    row->marked = goodline_kit_of(&g_line, CHECK_ONE).fault;
    if (row->repair != 0) return;
    row->repair = g_line.newest + 1u + (uint32_t)simrng_below(random, REPAIR_AFTER);
    row->last = row->repair + END_AFTER;
}

static void watch(goodline_row *row) {
    if (g_line.good != 0 && !g_was_wrong[g_line.good] && is_red(row, g_line.good)) row->passed = true;
}

static bool turns_wrong(goodline_row *row, simrng_t *random) {
    if (!row->has_wrong_answers || row->wrong != 0 || simrng_below(random, WRONG_ONE_IN) != 0) return false;
    row->wrong = g_line.building;
    g_was_wrong[row->wrong] = true;
    return true;
}

static void end_build(goodline_row *row, simrng_t *random) {
    goodline_red red = {.check = CHECK_ONE};
    uint32_t landing = g_line.building;
    bool says_red = is_red(row, landing) != turns_wrong(row, random);
    (void)goodline_kit_end(&g_line, landing, &red, says_red ? 1 : 0);
}

static void withdraw_wrong(goodline_row *row, simrng_t *random) {
    if (row->wrong == 0 || simrng_below(random, AT_ONCE) != 0) return;
    (void)goodline_kit_withdraw(&g_line, row->wrong);
    row->wrong = 0;
}

static void move_by_hand(goodline_row *row, simrng_t *random) {
    uint32_t newest = g_line.newest;
    uint32_t good = (uint32_t)simrng_below(random, row->fault);
    if (!row->has_moves) return;
    if (simrng_below(random, BY_HAND_ONE_IN) == 0) (void)goodline_kit_outside(&g_line, newest + 1u + (uint32_t)simrng_below(random, FARTHEST_JUMP));
    if (newest < row->fault && g_line.newest > row->fault) row->fault = g_line.newest;
    row->last = larger(row->last, row->fault + 1u);
    if (simrng_below(random, BY_HAND_ONE_IN) == 0) (void)goodline_kit_good(&g_line, good, SIGN);
}

static void land_more(const goodline_row *row, uint32_t more) {
    bool waits = (row->has_moves || g_line.doubted != 0) && g_line.building == 0 && goodline_next_build(&g_line) == 0;
    if (waits || g_line.newest < row->last) goodline_kit_land_to(&g_line, g_line.newest + more);
}

static bool step(goodline_row *row, simrng_t *random) {
    uint32_t more = (uint32_t)simrng_below(random, AT_ONCE);
    uint32_t next = goodline_next_build(&g_line);
    if (next != 0) (void)goodline_kit_start(&g_line, next);
    land_more(row, more);
    move_by_hand(row, random);
    if (g_line.building != 0 && simrng_below(random, AT_ONCE) == 0) end_build(row, random);
    watch(row);
    withdraw_wrong(row, random);
    if (g_line.building == 0) blame(row, random);
    return row->repair == 0 || g_line.good < row->last || g_line.newest < row->last;
}

static goodline_row play(simrng_t *random, goodline_row row) {
    row.fault = FIRST_FAULT + (uint32_t)simrng_below(random, FAULT_BELOW);
    row.last = row.fault + 1u;
    memset(&g_line, 0, sizeof g_line);
    memset(g_was_wrong, 0, sizeof g_was_wrong);
    goodline_kit_land_to(&g_line, 1);
    (void)goodline_kit_green(&g_line, 1);
    for (uint32_t round = 0; round < ROUNDS && step(&row, random); round++) continue;
    return row;
}

static uint32_t play_all(ctest_t *test, goodline_row kind) {
    simrng_t random;
    uint32_t wrong = 0;
    uint32_t passed = 0;
    uint32_t unfinished = 0;
    uint32_t longest = 0;
    uint32_t false_steps = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < ROWS; index++) {
        goodline_row row = play(&random, kind);
        if (row.has_false_step) false_steps++;
        if (row.marked != row.fault) wrong++;
        if (row.passed) passed++;
        if (row.repair == 0 || g_line.good < row.repair) unfinished++;
        longest = larger(longest, row.fault);
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, passed, 0);
    CHECK_EQ_U64(test, unfinished, 0);
    CHECK_EQ_U64(test, false_steps, 0);
    return longest;
}

static void t_every_planted_fault_is_marked_and_never_passed(ctest_t *test) {
    CHECK_EQ_U64(test, play_all(test, (goodline_row){0}), FIRST_FAULT + FAULT_BELOW - 1);
}

static void t_wrong_answers_that_are_withdrawn_hide_no_fault(ctest_t *test) {
    CHECK_EQ_U64(test, play_all(test, (goodline_row){.has_wrong_answers = true}), FIRST_FAULT + FAULT_BELOW - 1);
}

static void t_moves_by_hand_hide_no_fault(ctest_t *test) {
    CHECK(test, play_all(test, (goodline_row){.has_moves = true}) >= FIRST_FAULT + FAULT_BELOW - 1);
}

static void begin(uint32_t good, uint32_t newest) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, good);
    (void)goodline_kit_green(&g_line, good);
    goodline_kit_land_to(&g_line, newest);
}

static uint32_t found_in(const goodline_row *row) {
    goodline_span span = goodline_span_of(&g_line, CHECK_ONE);
    landblame_answer answer = ask(row, &span);
    return answer.kind == LANDBLAME_CHANGE ? span.landings[answer.step] : 0;
}

static uint32_t found(uint32_t fault) {
    return found_in(&(goodline_row){.fault = fault});
}

static void t_a_fault_under_a_withdrawn_green_is_found(ctest_t *test) {
    begin(5, 10);
    (void)goodline_kit_green(&g_line, 10);
    goodline_kit_land_to(&g_line, 20);
    (void)goodline_kit_start(&g_line, 20);
    (void)goodline_kit_withdraw(&g_line, 10);
    (void)goodline_kit_end(&g_line, 20, &(goodline_red){.check = CHECK_ONE}, 1);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 5);
    CHECK_EQ_U64(test, found(8), 8);
}

static void t_a_fault_whose_repair_was_withdrawn_is_found_again(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_green(&g_line, 12);
    (void)goodline_kit_withdraw(&g_line, 12);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 4);
    CHECK_EQ_U64(test, found(7), 7);
}

static void t_a_fault_after_a_withdrawn_red_is_found(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_withdraw(&g_line, 9);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    goodline_kit_land_to(&g_line, 16);
    (void)goodline_kit_red(&g_line, 16, CHECK_ONE);
    CHECK_EQ_U64(test, found(11), 11);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 11), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 10);
}

static void break_and_repair(void) {
    begin(4, 10);
    (void)goodline_kit_red(&g_line, 10, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 6);
    goodline_kit_land_to(&g_line, 13);
}

static void check_second_fault(ctest_t *test) {
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 13);
    CHECK_EQ_U64(test, found_in(&(goodline_row){.fault = 6, .repair = 12, .second_fault = 16}), 16);
}

static void t_a_tree_where_another_check_was_red_is_a_first_step(ctest_t *test) {
    break_and_repair();
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 13, CHECK_TWO), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_TWO, 13), GOODLINE_APPLIED);
    goodline_kit_land_to(&g_line, 18);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 18, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_TWO).state, GOODLINE_FREE);
    check_second_fault(test);
}

static void t_a_tree_that_owes_another_check_is_a_first_step(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, true}};
    break_and_repair();
    CHECK_EQ_U64(test, goodline_kit_owed(&g_line, 13, CHECK_TWO), GOODLINE_APPLIED);
    goodline_kit_land_to(&g_line, 18);
    (void)goodline_kit_start(&g_line, 18);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 18, reds, 2), GOODLINE_APPLIED);
    check_second_fault(test);
}

static void t_a_newest_tree_that_owes_this_check_is_no_first_step(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_owed(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 7, CHECK_ONE), GOODLINE_APPLIED);
    goodline_kit_land_to(&g_line, 14);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 14, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 4);
    CHECK_EQ_U64(test, found(6), 6);
}

static void t_the_steps_fit_into_a_question(ctest_t *test) {
    CHECK_EQ_U64(test, GOODLINE_STEPS, LANDBLAME_STEPS);
}

CTEST_SUITE("goodline_random",
            {"every_planted_fault_is_marked_and_never_passed", t_every_planted_fault_is_marked_and_never_passed},
            {"the_steps_fit_into_a_question", t_the_steps_fit_into_a_question},
            {"wrong_answers_that_are_withdrawn_hide_no_fault", t_wrong_answers_that_are_withdrawn_hide_no_fault},
            {"moves_by_hand_hide_no_fault", t_moves_by_hand_hide_no_fault},
            {"a_fault_under_a_withdrawn_green_is_found", t_a_fault_under_a_withdrawn_green_is_found},
            {"a_fault_whose_repair_was_withdrawn_is_found_again", t_a_fault_whose_repair_was_withdrawn_is_found_again},
            {"a_fault_after_a_withdrawn_red_is_found", t_a_fault_after_a_withdrawn_red_is_found},
            {"a_tree_where_another_check_was_red_is_a_first_step", t_a_tree_where_another_check_was_red_is_a_first_step},
            {"a_tree_that_owes_another_check_is_a_first_step", t_a_tree_that_owes_another_check_is_a_first_step},
            {"a_newest_tree_that_owes_this_check_is_no_first_step", t_a_newest_tree_that_owes_this_check_is_no_first_step})
