#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { HAND_CHANNEL = 2 };

static posting_content_state hand_state;

static void hand_set(uint8_t mode) {
    const ev_head head = {0};
    const editorial_channel_set event = {.channel = HAND_CHANNEL, .mode = mode, .enabled = 1, .lang_count = 1};
    posting_content_book_on_cset(&hand_state, &head, &event, (ev_bytes){0});
}

static void hand_describe(uint8_t mode) {
    const ev_head head = {0};
    const editorial_channel_desc event = {.channel = HAND_CHANNEL, .mode = mode, .service = 2, .enabled = 1, .lang_count = 1, .langs = {'e', 'n'}};
    posting_content_book_on_cdesc(&hand_state, &head, &event, (ev_bytes){0});
}

static bool hand_is(uint8_t mode) {
    const posting_content_channel *slot = &hand_state.channels[HAND_CHANNEL - 1u];
    return slot->mode == mode && (slot->has_desc == 0 || slot->desc.mode == mode) &&
           posting_content_by_hand(&hand_state, HAND_CHANNEL) == (mode != EDITORIAL_MODE_API);
}

static void t_hand_one_side_is_enough_and_both_end_it(ctest_t *test) {
    memset(&hand_state, 0, sizeof hand_state);
    CHECK(test, !posting_content_by_hand(&hand_state, HAND_CHANNEL));
    hand_set(EDITORIAL_MODE_MANUAL);
    CHECK(test, hand_is(EDITORIAL_MODE_MANUAL));
    hand_describe(EDITORIAL_MODE_API);
    CHECK(test, hand_is(EDITORIAL_MODE_MANUAL));
    hand_set(EDITORIAL_MODE_API);
    CHECK(test, hand_is(EDITORIAL_MODE_API));
    hand_describe(EDITORIAL_MODE_MANUAL);
    CHECK(test, hand_is(EDITORIAL_MODE_MANUAL));
    hand_set(EDITORIAL_MODE_DESK);
    CHECK(test, hand_is(EDITORIAL_MODE_DESK));
    hand_set(EDITORIAL_MODE_API);
    CHECK(test, hand_is(EDITORIAL_MODE_MANUAL));
    hand_describe(EDITORIAL_MODE_API);
    CHECK(test, hand_is(EDITORIAL_MODE_API));
}

static void t_hand_no_channel_is_not_by_hand(ctest_t *test) {
    memset(&hand_state, 0, sizeof hand_state);
    CHECK(test, !posting_content_by_hand(NULL, HAND_CHANNEL));
    CHECK(test, !posting_content_by_hand(&hand_state, 0));
    CHECK(test, !posting_content_by_hand(&hand_state, POSTING_CONTENT_CHANNELS_CAP + 1u));
}

CTEST_SUITE("posting_content_hand",
            {"one_side_is_enough_and_both_end_it", t_hand_one_side_is_enough_and_both_end_it},
            {"no_channel_is_not_by_hand", t_hand_no_channel_is_not_by_hand})
