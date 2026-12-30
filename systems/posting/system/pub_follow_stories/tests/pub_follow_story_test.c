#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "ctest/ctest.h"
#include "ctest/property.h"
#include "systems/posting/system/pub_follow_stories/tests/follow_moves.h"
#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

enum { FOLLOW_ACTS = 8, FOLLOW_WAITS = 8, FOLLOW_PAUSE_S = 60, FOLLOW_RIGHTS = 4 };

static const uint32_t follow_waits[FOLLOW_WAITS] = {0, 1, 1, 2, 4, 5, 60, 3600};

static const uint16_t follow_rights[FOLLOW_RIGHTS] = {
    EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_CHAN_CAN_DELETE,
    EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE};

static uint32_t follow_draw(ctest_draw_t *draw, uint32_t bound) {
    return (uint32_t)ctest_draw_below(draw, bound);
}

static bool follow_act(ctest_draw_t *draw) {
    const uint32_t card = follow_draw(draw, FOLLOW_DECK + 1u);
    const uint32_t wait = card == 0 ? 0 : follow_draw(draw, FOLLOW_WAITS);
    if (card == 0) return false;
    follow_play(follow_useful_card(card - 1u));
    follow_wait(follow_waits[wait]);
    if (follow_waits[wait] >= FOLLOW_PAUSE_S) follow_judge_pause();
    return true;
}

static void whoever_must_know_is_told(ctest_t *test, ctest_draw_t *draw) {
    const uint16_t rights = follow_rights[follow_draw(draw, FOLLOW_RIGHTS)];
    const uint32_t first_clock = follow_draw(draw, FOLLOW_CLOCKS);
    uint32_t acts = 0;
    follow_now()->is_told_aloud = getenv("STORY_TELL") != NULL ? 1 : 0;
    follow_open(test, rights);
    follow_go_online();
    follow_now()->first_clock = first_clock;
    while (acts < FOLLOW_ACTS && follow_act(draw)) acts++;
    if (follow_now()->is_by_hand != 0) follow_play(FOLLOW_MOVE_BACK_TO_API);
    follow_play(FOLLOW_MOVE_SWITCH_ON);
    follow_settle();
    follow_judge_rest();
    CHECK_EQ_STR(test, follow_rule_name(follow_now()->broken), "none");
    CHECK_EQ_STR(test, follow_now()->how == NULL ? "" : follow_now()->how, "");
}

static void t_whoever_must_know_is_told(ctest_t *test) {
    CHECK_PROPERTY(test, whoever_must_know_is_told);
}

CTEST_SUITE("pub_follow_story", {"whoever_must_know_is_told", t_whoever_must_know_is_told})
