#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static char side_text[1024];

static uint8_t side_said(uint8_t setting, uint8_t descriptor) {
    return posting_channel_mode_by_descriptor(posting_channel_mode_by_setting(0, setting), descriptor);
}

static const char *side_mode(uint8_t setting, uint8_t descriptor) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_mode(&buf, side_said(setting, descriptor), 3);
    return side_text;
}

static const char *side_note(uint8_t setting, uint8_t descriptor) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_note(&buf, side_said(setting, descriptor), 3);
    return side_text;
}

static void t_channel_side_agreeing_sides_need_no_call(ctest_t *test) {
    CHECK_EQ_STR(test, side_mode(0, 0), "");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_API, EDITORIAL_MODE_API), "Mode that counts: API, Simple posts by itself.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_MANUAL), "Mode that counts: by hand, a person posts.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK), "Mode that counts: desk, the desk posts.\n");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_API, EDITORIAL_MODE_API), "");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_MANUAL), "");
}

static void t_channel_side_names_the_one_call_that_ends_it(ctest_t *test) {
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL),
                 "Mode that counts: by hand, a person posts.\nOnly the descriptor of the channel says so, and that is enough: Simple sends"
                 " nothing there. To end that call posting_channel_desc_set with channel=3, mode=1, its service (1 to 8) and its other"
                 " values as they are.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_DESK, EDITORIAL_MODE_API),
                 "Mode that counts: desk, the desk posts.\nOnly the setting of the channel says so, and that is enough: Simple sends"
                 " nothing there. To end that call posting_channel_set with channel=3, mode=1 and its other values as they are.\n");
}

static void t_channel_side_the_note_names_the_same_call(ctest_t *test) {
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL),
                 " note=Simple sends nothing to this channel, because its descriptor alone still says so; to end that call"
                 " posting_channel_desc_set with channel=3, mode=1, its service (1 to 8) and its other values as they are;"
                 " that does not send this post");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_API),
                 " note=Simple sends nothing to this channel, because its setting alone still says so; to end that call"
                 " posting_channel_set with channel=3, mode=1 and its other values as they are; that does not send this post");
}

CTEST_SUITE("channel_side",
            {"agreeing_sides_need_no_call", t_channel_side_agreeing_sides_need_no_call},
            {"names_the_one_call_that_ends_it", t_channel_side_names_the_one_call_that_ends_it},
            {"the_note_names_the_same_call", t_channel_side_the_note_names_the_same_call})
