#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

enum {
    TABLE_DISABLED = 1u,
    TABLE_OFF = 2u,
    TABLE_STOPPED = 4u,
    TABLE_PAUSED = 8u,
    TABLE_NO_PLACE = 16u,
    TABLE_OLD_LIVE = 32u,
    TABLE_QUIET = 64u,
    TABLE_NO_YES = 128u,
    TABLE_TOO_LONG = 256u,
    TABLE_NO_KEY = 512u,
    TABLE_BY_HAND = 1024u,
    TABLE_AT_DESK = 2048u,
    TABLE_NOT_ALLOWED = 4096u,
    TABLE_HANDED = 8192u
};

typedef struct switch_source_table_row {
    int64_t now_utc;
    uint16_t flags;
    uint8_t why;
    uint8_t is_listed;
    uint8_t waits;
    uint8_t reserved[3];
} switch_source_table_row;

static const switch_source_table_row switch_source_table_rows[GOES_OUT_WHYS] = {
    {0, 0u, GOES_OUT_BY_ITSELF, 1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_DISABLED, GOES_OUT_DISABLED, 1u, SWITCH_LIST_WAITS_ENABLED, {0}},
    {0, TABLE_OFF, GOES_OUT_OFF, 1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_STOPPED, GOES_OUT_STOPPED, 1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_NO_PLACE, GOES_OUT_NO_PLACE, 1u, SWITCH_LIST_WAITS_PLACE, {0}},
    {0, TABLE_OLD_LIVE, GOES_OUT_OLD_ONLINE, 0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {5000, TABLE_QUIET, GOES_OUT_QUIET_DAY, 1u, SWITCH_LIST_WAITS_QUIET_DAY, {0}},
    {0, TABLE_PAUSED, GOES_OUT_PAUSED, 1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_NO_YES, GOES_OUT_NO_YES, 0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_TOO_LONG, GOES_OUT_TOO_LONG, 1u, SWITCH_LIST_WAITS_TOO_LONG, {0}},
    {0, TABLE_NO_KEY, GOES_OUT_NO_KEY, 1u, SWITCH_LIST_WAITS_KEY, {0}},
    {0, TABLE_BY_HAND, GOES_OUT_BY_HAND, 0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_AT_DESK, GOES_OUT_AT_THE_DESK, 0u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_PAUSED, GOES_OUT_LATER, 1u, SWITCH_LIST_WAITS_NOTHING, {0}},
    {0, TABLE_NOT_ALLOWED, GOES_OUT_NOT_ALLOWED, 1u, SWITCH_LIST_WAITS_WORD, {0}},
    {0, TABLE_HANDED, GOES_OUT_HANDED_OVER, 0u, SWITCH_LIST_WAITS_NOTHING, {0}}
};

static posting_content_pub *switch_source_table_pub(posting_content_post **post_out, ctest_t *test) {
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    *post_out = post;
    return switch_source_kit_pub(2u, post);
}

static void switch_source_table_apply_first(uint16_t flags, posting_content_pub *pub) {
    if ((flags & TABLE_DISABLED) != 0u) switch_source_kit_enable(1u, 0u);
    if ((flags & TABLE_OFF) != 0u) switch_source_kit_off(1u, false);
    if ((flags & TABLE_STOPPED) != 0u) switch_source_kit_stop(1u, 0);
    if ((flags & TABLE_PAUSED) != 0u) switch_source_kit_pause(1u, 0, 3600u);
    if ((flags & TABLE_NO_PLACE) != 0u) switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    if ((flags & TABLE_QUIET) != 0u) {
        pub->due_utc = 86405;
        switch_source_kit_quiet_day(1, pub->order + 1u);
    }
}

static void switch_source_table_apply_second(uint16_t flags, posting_content_post *post, posting_content_pub *pub) {
    if ((flags & TABLE_OLD_LIVE) != 0u) {
        pub->state = POSTING_BOOK_PUB_LIVE;
        pub->deletion = POSTING_BOOK_DELETION_NONE;
    }
    if ((flags & TABLE_NO_YES) != 0u) post->has_approval = 0u;
    if ((flags & TABLE_TOO_LONG) != 0u) switch_source_kit_limits(1u, 3u, 3u);
    if ((flags & TABLE_NO_KEY) != 0u) switch_source_kit_key_missing();
    if ((flags & TABLE_BY_HAND) != 0u) switch_source_kit_state()->channels[0].mode = EDITORIAL_MODE_MANUAL;
    if ((flags & TABLE_AT_DESK) != 0u) switch_source_kit_state()->channels[0].mode = EDITORIAL_MODE_DESK;
    if ((flags & TABLE_NOT_ALLOWED) != 0u) switch_source_kit_forbid("Text");
    if ((flags & TABLE_HANDED) != 0u) pub->is_handed = 1u;
}

static void switch_source_table_test_every_why(ctest_t *test) {
    for (uint32_t index = 0u; index < GOES_OUT_WHYS; index++) {
        const switch_source_table_row *row = &switch_source_table_rows[index];
        const uint32_t place = (uint32_t)POSTING_CONTENT_POSTS_CAP;
        posting_content_post *post = NULL;
        posting_content_pub *pub = switch_source_table_pub(&post, test);
        switch_list_item item;
        bool is_listed;
        switch_source_table_apply_first(row->flags, pub);
        switch_source_table_apply_second(row->flags, post, pub);
        is_listed = switch_source_kit_call(1u, row->now_utc, place, &item);
        CHECK(test, is_listed == (row->is_listed != 0u));
        if (row->is_listed != 0u) CHECK_EQ_U64(test, item.waits, row->waits);
    }
}

CTEST_SUITE("switch_source_table",
    {"every_why", switch_source_table_test_every_why})
