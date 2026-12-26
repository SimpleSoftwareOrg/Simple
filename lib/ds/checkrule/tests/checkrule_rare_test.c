#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkrule/checkrule.h"
#include "lib/ds/checkrule/tests/checkrule_kit.h"

enum { GROUPS = 12, LONG_AGO = 5000, LAST_RUN = 5000, LOOKS = 6, WEEK = 7, BACK = 500 };

static const uint32_t g_looks[LOOKS] = {300, 600, 1200, 2400, 3600, 4800};

static bool becomes_drawn(const checkrule_kit_case *given) {
    return checkrule_kit_moves(given, CHECKRULE_DRAWN, CHECKRULE_QUIET);
}

static void t_a_protected_group_is_never_drawn(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    CHECK(test, becomes_drawn(&given));
    for (uint32_t group = 0; group < GROUPS; group++) {
        given.facts.group = (checkrule_group)group;
        given.facts.state = CHECKRULE_ALWAYS;
        if (group == CHECKRULE_NO_GROUP) continue;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_PROTECTED));
        given.facts.state = CHECKRULE_DRAWN;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_PROTECTED));
    }
}

static uint32_t rarer_in(checkrule_kit_case *given, checkrule_state state) {
    uint32_t rarer = 0;
    given->facts.state = state;
    for (uint32_t index = 0; index < LOOKS; index++) {
        checkrule_answer answer = {0};
        checkrule_kit_runs(given, g_looks[index] - 1, g_looks[index]);
        answer = checkrule_kit_ask(given);
        rarer += answer.moves && answer.state != CHECKRULE_ALWAYS ? 1u : 0u;
    }
    return rarer;
}

static void t_nothing_becomes_rarer_while_we_only_record(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    for (uint32_t stage = 0; stage < CHECKRULE_KIT_STAGES; stage++) {
        bool switches = stage == CHECKRULE_SWITCH;
        bool may_remove = switches || stage == CHECKRULE_REPAIR || stage == CHECKRULE_ADD;
        given.facts.stage = (checkrule_stage)stage;
        given.facts.today = LONG_AGO;
        given.facts.yes = 0;
        given.facts.proof = 1;
        CHECK_EQ_U64(test, rarer_in(&given, CHECKRULE_ALWAYS), switches ? LOOKS : 0);
        CHECK_EQ_U64(test, rarer_in(&given, CHECKRULE_TRIAL), 0);
        given.facts.yes = 1;
        for (uint32_t state = CHECKRULE_TRIAL; state <= CHECKRULE_DRAWN; state++) {
            CHECK_EQ_U64(test, rarer_in(&given, (checkrule_state)state), may_remove ? LOOKS : 0);
        }
    }
}

static void t_only_in_switch_and_with_that_reason(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    for (uint32_t stage = 0; stage < CHECKRULE_KIT_STAGES; stage++) {
        given.facts.stage = (checkrule_stage)stage;
        given.facts.state = CHECKRULE_ALWAYS;
        CHECK(test, stage == CHECKRULE_SWITCH ? becomes_drawn(&given) : checkrule_kit_stays(&given, CHECKRULE_NOT_THIS_STAGE));
        given.facts.state = CHECKRULE_DRAWN;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_QUIET));
    }
}

static void t_each_figure_counts_at_its_edge(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.today--;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_FEW_DAYS));
    given.facts.today = 0;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_FEW_DAYS));
    given = checkrule_kit_good();
    given.figures.chance++;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_MAY_CATCH));
    given.figures.chance = UINT32_MAX;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_MAY_CATCH));
    given.figures.chance = 0;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_MAY_CATCH));
    given.figures.chance = 1;
    CHECK(test, becomes_drawn(&given));
    given.figures.wait_ms--;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHORT_WAIT));
}

static void t_an_unknown_wait_does_not_make_a_check_cheap(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.figures.runs = 400;
    given.figures.wait_timed = 40;
    given.figures.wait_ms = 60000;
    CHECK(test, becomes_drawn(&given));
    given.figures.wait_ms = 40000;
    CHECK(test, becomes_drawn(&given));
    given.figures.wait_ms--;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHORT_WAIT));
}

static void t_no_known_wait_is_a_short_wait(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.figures.wait_timed = 0;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHORT_WAIT));
    given.figures.wait_ms = 0;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHORT_WAIT));
    given.limits.drawn_wait_ms = 0;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHORT_WAIT));
    given.figures.wait_timed = 1;
    CHECK(test, becomes_drawn(&given));
}

static void t_a_look_before_enough_runs_is_no_look(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    checkrule_kit_case empty = {.limits = {.start_share = 1}};
    given.limits.looks[0] = 299;
    checkrule_kit_runs(&given, 0, 299);
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_FEW_RUNS));
    checkrule_kit_runs(&given, 0, 300);
    CHECK(test, becomes_drawn(&given));
    empty.facts = given.facts;
    CHECK(test, checkrule_kit_stays(&empty, CHECKRULE_FEW_RUNS));
}

static void t_looks_happen_only_at_300_600_1200(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    uint32_t look = 0;
    for (uint32_t runs = 1; runs <= LAST_RUN; runs++) {
        checkrule_kit_runs(&given, runs - 1, runs);
        if (look < LOOKS && runs == g_looks[look]) {
            CHECK(test, becomes_drawn(&given));
            look++;
        } else {
            CHECK(test, checkrule_kit_stays(&given, runs < 300 ? CHECKRULE_FEW_RUNS : CHECKRULE_NO_LOOK));
        }
    }
    CHECK_EQ_U64(test, look, LOOKS);
}

static void t_a_figure_that_is_good_at_350_waits_for_600(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.figures.chance++;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_MAY_CATCH));
    given.figures.chance--;
    checkrule_kit_runs(&given, 300, 350);
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_NO_LOOK));
    checkrule_kit_runs(&given, 350, 599);
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_NO_LOOK));
    checkrule_kit_runs(&given, 599, 640);
    CHECK(test, becomes_drawn(&given));
    checkrule_kit_runs(&given, 640, 640);
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_NO_LOOK));
}

static void t_three_moves_in_a_week_are_not_made(ctest_t *test) {
    uint32_t moves[3] = {0};
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.moves = moves;
    for (uint32_t day = 0; day < 3; day++) {
        given.facts.today = CHECKRULE_KIT_TODAY + day;
        if (day == 2) break;
        CHECK(test, becomes_drawn(&given));
        moves[given.facts.move_count++] = given.facts.today;
    }
    for (; given.facts.today < CHECKRULE_KIT_TODAY + WEEK; given.facts.today++) {
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_WEEK_FULL));
    }
    CHECK(test, becomes_drawn(&given));
    moves[given.facts.move_count++] = given.facts.today;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_WEEK_FULL));
    given.facts.today++;
    CHECK(test, becomes_drawn(&given));
}

static void t_a_move_of_a_later_day_counts(ctest_t *test) {
    static const uint32_t moves[2] = {CHECKRULE_KIT_TODAY + 1, UINT32_MAX};
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.moves = moves;
    given.facts.move_count = 1;
    CHECK(test, becomes_drawn(&given));
    given.facts.move_count = 2;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_WEEK_FULL));
}

static void t_after_a_return_300_new_runs_are_needed(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.figures.back_runs = BACK;
    for (uint32_t runs = BACK; runs < BACK + LAST_RUN; runs++) {
        uint32_t fresh = runs - BACK;
        bool look = fresh == 300 || fresh == 600 || (fresh != 0 && fresh % 1200 == 0);
        checkrule_kit_runs(&given, runs - 1, runs);
        CHECK(test, becomes_drawn(&given) == look);
    }
    given.figures.back_runs = UINT32_MAX;
    CHECK(test, checkrule_kit_stays(&given, CHECKRULE_FEW_RUNS));
}

CTEST_SUITE("checkrule_rare",
            {"r2_a_check_of_a_protected_group_is_never_drawn", t_a_protected_group_is_never_drawn},
            {"r3_nothing_becomes_rarer_while_we_only_record", t_nothing_becomes_rarer_while_we_only_record},
            {"r3_only_in_switch_and_with_that_reason", t_only_in_switch_and_with_that_reason},
            {"r4_each_figure_counts_at_its_edge", t_each_figure_counts_at_its_edge},
            {"r4_an_unknown_wait_does_not_make_a_check_cheap", t_an_unknown_wait_does_not_make_a_check_cheap},
            {"r4_no_known_wait_is_a_short_wait", t_no_known_wait_is_a_short_wait},
            {"r4_a_look_before_enough_runs_is_no_look", t_a_look_before_enough_runs_is_no_look},
            {"r4_looks_happen_only_at_300_600_1200", t_looks_happen_only_at_300_600_1200},
            {"r4_a_figure_that_is_good_at_350_waits_for_600", t_a_figure_that_is_good_at_350_waits_for_600},
            {"r4_three_moves_in_a_week_are_not_made", t_three_moves_in_a_week_are_not_made},
            {"r4_a_move_of_a_later_day_counts", t_a_move_of_a_later_day_counts},
            {"r6_after_a_return_300_new_runs_are_needed", t_after_a_return_300_new_runs_are_needed})
