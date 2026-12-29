#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "ctest/ctest.h"
#include "ctest/property.h"
#include "systems/posting/channels/chan_sync/stories/tests/story_moves.h"
#include "systems/posting/channels/chan_sync/stories/tests/story_world.h"

enum { STORY_ACTS = 60, STORY_WAITS = 8 };

static const uint32_t story_waits[STORY_WAITS] = {0, 1, 1, 5, 60, 300, 900, 7200};

static uint32_t story_draw(ctest_draw_t *draw, uint32_t bound) {
    return (uint32_t)ctest_draw_below(draw, bound);
}

static void story_check(ctest_t *test) {
    story_settle();
    CHECK_EQ_STR(test, story_rule_name(story_now()->broken), "none");
    CHECK_EQ_STR(test, story_now()->how == NULL ? "" : story_now()->how, "");
}

static bool story_act(ctest_draw_t *draw, uint32_t first_card, uint32_t only_channel) {
    const uint32_t card = story_draw(draw, STORY_DECK + 1u);
    const uint32_t wait = card == 0 ? 0 : story_draw(draw, STORY_WAITS);
    const uint32_t channel = card == 0 || only_channel != 0 ? only_channel : 1u + story_draw(draw, STORY_CHANNELS);
    if (card == 0) return false;
    story_play(story_card(first_card + card - 1u), channel);
    story_wait(story_waits[wait]);
    return true;
}

static void story_tells(ctest_t *test, ctest_draw_t *draw, uint32_t first_card, uint32_t only_channel) {
    uint32_t acts = 0;
    story_tell(getenv("STORY_TELL") != NULL);
    story_open();
    while (acts < STORY_ACTS && story_act(draw, first_card, only_channel)) acts++;
    story_check(test);
}

static void posts_first(ctest_t *test, ctest_draw_t *draw) {
    story_tells(test, draw, 0, 0);
}

static void answers_first(ctest_t *test, ctest_draw_t *draw) {
    story_tells(test, draw, STORY_DECK / 3, 0);
}

static void one_channel(ctest_t *test, ctest_draw_t *draw) {
    const uint32_t channel = STORY_CHANNELS - story_draw(draw, STORY_CHANNELS);
    story_tells(test, draw, STORY_DECK / 2, channel);
}

static void t_posts_first(ctest_t *test) {
    CHECK_PROPERTY(test, posts_first);
}

static void t_answers_first(ctest_t *test) {
    CHECK_PROPERTY(test, answers_first);
}

static void t_one_channel(ctest_t *test) {
    CHECK_PROPERTY(test, one_channel);
}

CTEST_SUITE("chan_sync_story", {"posts_first", t_posts_first}, {"answers_first", t_answers_first}, {"one_channel", t_one_channel})
