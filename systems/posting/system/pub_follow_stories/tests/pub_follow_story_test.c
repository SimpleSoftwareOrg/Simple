#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "ctest/ctest.h"
#include "ctest/property.h"
#include "systems/posting/system/pub_follow_stories/tests/follow_moves.h"
#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

enum { FOLLOW_ACTS = 40, FOLLOW_WAITS = 8, FOLLOW_PAUSE_S = 60 };

static const uint32_t follow_waits[FOLLOW_WAITS] = {0, 1, 1, 2, 4, 5, 60, 3600};

static uint32_t follow_draw(ctest_draw_t *draw, uint32_t bound) {
    return (uint32_t)ctest_draw_below(draw, bound);
}

static bool follow_act(ctest_draw_t *draw, uint32_t first_card) {
    const uint32_t card = follow_draw(draw, FOLLOW_DECK + 1u);
    const uint32_t wait = card == 0 ? 0 : follow_draw(draw, FOLLOW_WAITS);
    if (card == 0) return false;
    follow_play(follow_card(first_card + card - 1u));
    follow_wait(follow_waits[wait]);
    if (follow_waits[wait] >= FOLLOW_PAUSE_S) follow_judge_pause();
    return true;
}

static void follow_tells(ctest_t *test, ctest_draw_t *draw, uint32_t first_card, uint16_t flags) {
    uint32_t acts = 0;
    follow_now()->is_told_aloud = getenv("STORY_TELL") != NULL ? 1 : 0;
    follow_open(test, flags);
    follow_go_online();
    while (acts < FOLLOW_ACTS && follow_act(draw, first_card)) acts++;
    if (follow_now()->is_by_hand != 0) follow_play(FOLLOW_MOVE_BACK_TO_API);
    follow_play(FOLLOW_MOVE_SWITCH_ON);
    follow_settle();
    follow_judge_rest();
    CHECK_EQ_STR(test, follow_rule_name(follow_now()->broken), "none");
    CHECK_EQ_STR(test, follow_now()->how == NULL ? "" : follow_now()->how, "");
}

static void can_all(ctest_t *test, ctest_draw_t *draw) {
    follow_tells(test, draw, 0, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
}

static void cannot_delete(ctest_t *test, ctest_draw_t *draw) {
    follow_tells(test, draw, FOLLOW_DECK / 3, EDITORIAL_CHAN_CAN_EDIT);
}

static void cannot_edit(ctest_t *test, ctest_draw_t *draw) {
    follow_tells(test, draw, 0, EDITORIAL_CHAN_CAN_DELETE);
}

static void t_can_all(ctest_t *test) {
    CHECK_PROPERTY(test, can_all);
}

static void t_cannot_delete(ctest_t *test) {
    CHECK_PROPERTY(test, cannot_delete);
}

static void t_cannot_edit(ctest_t *test) {
    CHECK_PROPERTY(test, cannot_edit);
}

CTEST_SUITE("pub_follow_story", {"can_all", t_can_all}, {"cannot_delete", t_cannot_delete}, {"cannot_edit", t_cannot_edit})
