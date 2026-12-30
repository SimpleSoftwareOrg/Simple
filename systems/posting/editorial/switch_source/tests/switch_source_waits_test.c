#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

static uint32_t switch_source_waits_pub_place(uint32_t slot) {
    return (uint32_t)POSTING_CONTENT_POSTS_CAP + slot;
}

static posting_content_pub *switch_source_waits_pub_fixture(uint8_t flags) {
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, flags);
    post = switch_source_kit_post(1u, 1u);
    (void)switch_source_kit_approve(post, PC_FORM_SEND);
    pub = switch_source_kit_pub(2u, post);
    return pub;
}

static void switch_source_waits_test_enabled(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_enable(1u, 0u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_ENABLED);
}

static void switch_source_waits_test_place(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_PLACE);
}

static void switch_source_waits_test_quiet_day(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    posting_last_look_date *date = &switch_source_kit_state()->last_look.dates[0];
    pub->due_utc = 86405;
    switch_source_kit_quiet_day(1, pub->order + 1u);
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_QUIET_DAY);
    date->order = pub->order;
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
}

static void switch_source_waits_test_quiet_weekday(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    posting_last_look_channel *channel = &switch_source_kit_state()->last_look.channels[0];
    uint32_t weekday = posting_zone_weekday(1);
    pub->due_utc = 86405;
    channel->weekday_order[weekday] = pub->order + 1u;
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_QUIET_DAY);
}

static void switch_source_waits_test_too_long_edge_and_over(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_limits(1u, 4u, 4u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    switch_source_kit_limits(1u, 3u, 3u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_TOO_LONG);
}

static void switch_source_waits_test_word(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_forbid("Text");
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_WORD);
}

static void switch_source_waits_test_key(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_key_missing();
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_KEY);
    switch_source_kit_key_there();
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
}

static void switch_source_waits_test_too_long_by_picture(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    post->image_count = 1u;
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    (void)switch_source_kit_pub(2u, post);
    switch_source_kit_limits(1u, 10u, 3u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_TOO_LONG);
    switch_source_kit_limits(1u, 10u, 4u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
}

static void switch_source_waits_test_first_of_the_order(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    pub->due_utc = 86405;
    switch_source_kit_quiet_day(1, pub->order + 1u);
    switch_source_kit_limits(1u, 1u, 1u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    switch_source_kit_enable(1u, 0u);
    switch_source_kit_key_missing();
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_ENABLED);
}

static void switch_source_waits_test_place_before_quiet_and_long(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    pub->due_utc = 86405;
    switch_source_kit_quiet_day(1, pub->order + 1u);
    switch_source_kit_limits(1u, 1u, 1u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_PLACE);
}

static void switch_source_waits_test_quiet_before_long(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    pub->due_utc = 86405;
    switch_source_kit_quiet_day(1, pub->order + 1u);
    switch_source_kit_limits(1u, 1u, 1u);
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_QUIET_DAY);
}

static void switch_source_waits_test_key_only_when_nothing_else(ctest_t *test) {
    switch_list_item item;
    (void)switch_source_waits_pub_fixture(0u);
    switch_source_kit_key_missing();
    switch_source_kit_limits(1u, 3u, 3u);
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_TOO_LONG);
    switch_source_kit_limits(1u, 2200u, 1024u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_PLACE);
}

static void switch_source_waits_test_deletion_only_waits_nothing_or_enabled(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    posting_last_look_date *date = &switch_source_kit_state()->last_look.dates[0];
    pub->state = POSTING_BOOK_PUB_LIVE;
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    pub->due_utc = 0;
    date->is_used = 1u;
    date->local_day = 1;
    date->order = pub->order + 1u;
    switch_source_kit_limits(1u, 1u, 1u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    switch_source_kit_enable(1u, 0u);
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_ENABLED);
}

static void switch_source_waits_test_post_waits_follow_same_rule(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    switch_source_kit_limits(1u, 1u, 1u);
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_TOO_LONG);
    switch_source_kit_enable(1u, 0u);
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_ENABLED);
}

static void switch_source_waits_test_disabled_before_everything_for_under_way(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    pub->state = POSTING_BOOK_PUB_UNKNOWN;
    pub->is_lost = 1u;
    switch_source_kit_enable(1u, 0u);
    switch_source_kit_key_missing();
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_ENABLED);
    CHECK_EQ_U64(test, item.is_under_way, 1u);
}

static void switch_source_waits_test_edit_call_out_keeps_row_without_yes(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub = switch_source_waits_pub_fixture(0u);
    pub->due_utc = 0u;
    pub->change = POSTING_BOOK_CHANGE_CALL_OUT;
    switch_source_kit_state()->posts[0].approved_hash[0] ^= 1u;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_NEW_TEXT);
    CHECK_EQ_U64(test, item.is_under_way, 1u);
}

static void switch_source_waits_test_a_post_nobody_planned_waits_for_its_time(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_TIME);
    switch_source_kit_key_missing();
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_KEY);
    switch_source_kit_key_there();
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
}

static posting_content_post *switch_source_waits_unplanned(void) {
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    (void)switch_source_kit_approve(post, PC_FORM_SEND);
    return post;
}

static void switch_source_waits_check_both(ctest_t *test, uint8_t waits, uint8_t has_no_time) {
    switch_list_item item;
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.waits, waits);
    CHECK_EQ_U64(test, item.has_no_time, has_no_time);
}

static void switch_source_waits_test_no_time_stands_beside_every_other_wait(ctest_t *test) {
    (void)switch_source_waits_unplanned();
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_TIME, 1u);
    switch_source_kit_key_missing();
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_KEY, 1u);
    switch_source_kit_forbid("Text");
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_WORD, 1u);
    (void)switch_source_waits_unplanned();
    switch_source_kit_limits(1u, 1u, 1u);
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_TOO_LONG, 1u);
    switch_source_kit_state()->places.channel_route_ids[0].present = 0u;
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_PLACE, 1u);
    switch_source_kit_enable(1u, 0u);
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_ENABLED, 1u);
}

static void switch_source_waits_test_a_planned_post_and_a_deletion_have_no_such_word(ctest_t *test) {
    switch_list_item item;
    posting_content_pub *pub;
    posting_content_post *post = switch_source_waits_unplanned();
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_NOTHING, 0u);
    switch_source_kit_key_missing();
    switch_source_waits_check_both(test, SWITCH_LIST_WAITS_KEY, 0u);
    pub = switch_source_waits_pub_fixture(0u);
    pub->state = POSTING_BOOK_PUB_LIVE;
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    pub->due_utc = 0;
    CHECK(test, switch_source_kit_call(1u, 5000, switch_source_waits_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_DELETION);
    CHECK_EQ_U64(test, item.has_no_time, 0u);
}

CTEST_SUITE("switch_source_waits",
    {"no_time_beside_every_other_wait", switch_source_waits_test_no_time_stands_beside_every_other_wait},
    {"planned_and_deletion_have_no_such_word", switch_source_waits_test_a_planned_post_and_a_deletion_have_no_such_word},
    {"enabled", switch_source_waits_test_enabled},
    {"place", switch_source_waits_test_place},
    {"quiet_day", switch_source_waits_test_quiet_day},
    {"quiet_weekday", switch_source_waits_test_quiet_weekday},
    {"too_long_edge_and_over", switch_source_waits_test_too_long_edge_and_over},
    {"word", switch_source_waits_test_word},
    {"key", switch_source_waits_test_key},
    {"too_long_by_picture", switch_source_waits_test_too_long_by_picture},
    {"first_of_the_order", switch_source_waits_test_first_of_the_order},
    {"place_before_quiet_and_long", switch_source_waits_test_place_before_quiet_and_long},
    {"quiet_before_long", switch_source_waits_test_quiet_before_long},
    {"key_only_when_nothing_else", switch_source_waits_test_key_only_when_nothing_else},
    {"deletion_only_waits_nothing_or_enabled", switch_source_waits_test_deletion_only_waits_nothing_or_enabled},
    {"post_waits_follow_same_rule", switch_source_waits_test_post_waits_follow_same_rule},
    {"disabled_before_everything_for_under_way", switch_source_waits_test_disabled_before_everything_for_under_way},
    {"edit_call_out_keeps_row_without_yes", switch_source_waits_test_edit_call_out_keeps_row_without_yes},
    {"a_post_nobody_planned_waits_for_its_time", switch_source_waits_test_a_post_nobody_planned_waits_for_its_time})
