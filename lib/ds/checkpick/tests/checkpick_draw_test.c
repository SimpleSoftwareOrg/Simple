#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkpick/checkpick.h"
#include "lib/ds/checkpick/tests/checkpick_kit.h"

enum { EDITS = 100000, NUMBERS = 6, KNOWN = 6, MANY = 300, FAR = 1000003 };

typedef struct known_draw {
    uint64_t number;
    uint64_t random;
    uint32_t thousandth;
} known_draw;

static const uint64_t g_numbers[NUMBERS] = {0, 1, 2, 0x8000000000000001u, 0x5be0cd19137e2179u, UINT64_MAX};

static const known_draw g_known[KNOWN] = {{1, 0, 291},          {2, 0, 411},          {1, 1, 539},
                                          {12, 2026, 492},      {4, UINT64_MAX, 38}, {10, UINT64_MAX, 667}};

static checkpick_check g_checks[MANY];
static checkpick_check g_turned[MANY];
static checkpick_answer g_first;

static checkpick_check drawn_check(uint64_t number, uint32_t share) {
    checkpick_check check = checkpick_kit_check(number, CHECKRULE_DRAWN, 1);
    check.share = share;
    return check;
}

static uint32_t draws_in_all_edits(uint64_t number, uint32_t share) {
    checkpick_check check = drawn_check(number, share);
    uint32_t drawn = 0;
    for (uint32_t random = 0; random < EDITS; random++) drawn += checkpick_kit_draws(&check, random) ? 1u : 0u;
    return drawn;
}

static void t_one_in_ten_is_one_in_ten(ctest_t *test) {
    for (uint32_t index = 0; index < NUMBERS; index++) {
        uint32_t drawn = draws_in_all_edits(g_numbers[index], CHECKPICK_KIT_ONE_IN_TEN);
        CHECK(test, drawn >= 9500);
        CHECK(test, drawn <= 10500);
    }
}

static void t_two_drawn_checks_are_not_drawn_together(ctest_t *test) {
    for (uint32_t index = 0; index < NUMBERS; index++) {
        checkpick_check one = drawn_check(g_numbers[index], CHECKPICK_KIT_ONE_IN_TEN);
        checkpick_check other = drawn_check(g_numbers[(index + 1) % NUMBERS], CHECKPICK_KIT_ONE_IN_TEN);
        uint32_t together = 0;
        for (uint32_t random = 0; random < EDITS; random++) {
            together += checkpick_kit_draws(&one, random) && checkpick_kit_draws(&other, random) ? 1u : 0u;
        }
        CHECK(test, together >= 800);
        CHECK(test, together <= 1200);
    }
}

static void t_the_share_holds_at_both_ends(ctest_t *test) {
    CHECK_EQ_U64(test, draws_in_all_edits(1, 0), 0);
    CHECK_EQ_U64(test, draws_in_all_edits(1, CHECKPICK_KIT_EVERY), EDITS);
    CHECK_EQ_U64(test, draws_in_all_edits(1, UINT32_MAX), EDITS);
    CHECK(test, draws_in_all_edits(1, 1) > 0);
    CHECK(test, draws_in_all_edits(1, CHECKPICK_KIT_EVERY - 1) < EDITS);
}

static void t_a_draw_can_be_worked_out_again(ctest_t *test) {
    for (uint32_t index = 0; index < KNOWN; index++) {
        checkpick_check check = drawn_check(g_known[index].number, g_known[index].thousandth);
        CHECK(test, !checkpick_kit_draws(&check, g_known[index].random));
        check.share++;
        CHECK(test, checkpick_kit_draws(&check, g_known[index].random));
    }
}

static bool same_picks(const checkpick_answer *answer, const checkpick_check *checks) {
    if (answer->picked != g_first.picked || answer->expected_ms != g_first.expected_ms) return false;
    for (uint32_t place = 0; place < MANY; place++) {
        checkpick_pick now = answer->picks[place];
        checkpick_pick before = g_first.picks[place];
        if (now.reason != before.reason || checks[now.row].number != g_checks[before.row].number) return false;
    }
    return true;
}

static void t_the_same_number_gives_the_same_picks(ctest_t *test) {
    uint32_t others = 0;
    for (uint32_t row = 0; row < MANY; row++) {
        checkrule_state state = row % 5 == 0 ? CHECKRULE_TRIAL : CHECKRULE_DRAWN;
        g_checks[row] = checkpick_kit_check((uint64_t)row * FAR, state, row % 7 + 1);
        g_turned[MANY - 1 - row] = g_checks[row];
    }
    for (uint32_t random = 0; random < MANY; random++) {
        g_first = *checkpick_kit_choose(g_checks, MANY, MANY, random);
        CHECK(test, same_picks(checkpick_kit_choose(g_checks, MANY, MANY, random), g_checks));
        CHECK(test, same_picks(checkpick_kit_choose(g_turned, MANY, MANY, random), g_turned));
        others += same_picks(checkpick_kit_choose(g_checks, MANY, MANY, random + 1), g_checks) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, others, MANY);
}

CTEST_SUITE("checkpick_draw",
            {"r8_one_in_ten_is_one_in_ten", t_one_in_ten_is_one_in_ten},
            {"r8_two_drawn_checks_are_not_drawn_together", t_two_drawn_checks_are_not_drawn_together},
            {"r8_the_share_holds_at_both_ends", t_the_share_holds_at_both_ends},
            {"r8_a_draw_can_be_worked_out_again", t_a_draw_can_be_worked_out_again},
            {"r8_the_same_number_gives_the_same_picks", t_the_same_number_gives_the_same_picks})
