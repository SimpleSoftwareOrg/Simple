#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"

enum { LEAVES_CHANNEL = 2, LEAVES_DAY = 20000, LEAVES_DAY_S = 86400, LEAVES_ZONE_S = 7200, LEAVES_WEEK = 127 };

static const int64_t LEAVES_LATE_EVENING = (int64_t)LEAVES_DAY * LEAVES_DAY_S + 23 * 3600;

static posting_content_state leaves_state;
static const ev_head leaves_head = {.seq = 1};
static const uint8_t leaves_pub[EDITORIAL_ID_BYTES] = {7};

static void leaves_hand_over(void) {
    const editorial_pub_due due = {.pub_id = {7}, .post_id = {8}, .due_utc = LEAVES_LATE_EVENING, .revision = 1,
                                   .channel = LEAVES_CHANNEL, .mode = EDITORIAL_MODE_API};
    posting_content_book_on_pdue(&leaves_state, &leaves_head, &due);
}

static void leaves_open(void) {
    memset(&leaves_state, 0, sizeof leaves_state);
    leaves_hand_over();
}

static posting_stay leaves_why(int64_t after_s, uint16_t operation) {
    const posting_content_call call = {.pub_id = leaves_pub, .time_us = (LEAVES_LATE_EVENING + after_s) * 1000000, .operation = operation};
    static posting_content_view view;
    const posting_stay why = posting_content_stays(&leaves_state, &call);
    return posting_content_lookup_to_call(&leaves_state, &call, &view) == (why == POSTING_STAY_NOT) ? why : (posting_stay)99;
}

static void leaves_quiet(int32_t local_day, bool is_quiet) {
    const editorial_rule_quiet_date date = {.local_day = local_day};
    if (is_quiet) posting_content_book_on_quiet(&leaves_state, &leaves_head, &date);
    else posting_content_book_on_unquiet(&leaves_state, &leaves_head, &date);
}

static void t_leaves_every_first_send_and_no_change(ctest_t *test) {
    static const uint16_t changes[] = {CHANNELS_OP_CHECK, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE, CHANNELS_OP_TOKEN_REFRESH};
    leaves_open();
    CHECK_EQ_U64(test, leaves_why(21600, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, leaves_why(21601, CHANNELS_OP_SEND), POSTING_STAY_LATE);
    CHECK_EQ_U64(test, leaves_why(21601, CHANNELS_OP_PUBLISH_STEP), POSTING_STAY_LATE);
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) CHECK_EQ_U64(test, leaves_why(99999, changes[index]), POSTING_STAY_NOT);
}

static void t_leaves_within_the_limit_that_was_set(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = 60};
    leaves_open();
    posting_content_book_on_limit(&leaves_state, &leaves_head, &limit);
    CHECK_EQ_U64(test, leaves_why(60, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, leaves_why(61, CHANNELS_OP_SEND), POSTING_STAY_LATE);
}

static void t_leaves_while_the_channel_is_on(ctest_t *test) {
    channels_switch_set toggle = {.person = 0, .channel = LEAVES_CHANNEL, .enabled = 0};
    leaves_open();
    posting_content_book_on_switch(&leaves_state, &leaves_head, &toggle);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    toggle.person = 3;
    posting_content_book_on_switch(&leaves_state, &leaves_head, &toggle);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_OFF);
    toggle.enabled = 1;
    posting_content_book_on_switch(&leaves_state, &leaves_head, &toggle);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
}

static void leaves_enable(bool is_descriptor, uint8_t enabled) {
    const editorial_channel_set set = {.channel = LEAVES_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = enabled, .lang_count = 1};
    const editorial_channel_desc desc = {.channel = LEAVES_CHANNEL, .mode = EDITORIAL_MODE_API, .service = 2, .enabled = enabled,
                                         .lang_count = 1, .langs = {'e', 'n'}};
    if (is_descriptor) posting_content_book_on_cdesc(&leaves_state, &leaves_head, &desc, (ev_bytes){0});
    else posting_content_book_on_cset(&leaves_state, &leaves_head, &set, (ev_bytes){0});
}

static void t_leaves_while_the_channel_is_enabled_the_last_word_counts(ctest_t *test) {
    leaves_open();
    for (uint32_t round = 0; round < 4u; round++) {
        leaves_enable(round % 2u == 0, 0);
        CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_OFF);
        leaves_enable(round / 2u == 0, 1);
        CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    }
}

static void t_leaves_unless_its_day_at_the_venue_became_quiet(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = LEAVES_ZONE_S, .dst_offset_s = LEAVES_ZONE_S, .dst_start_month = 3, .dst_end_month = 10};
    leaves_open();
    leaves_quiet(LEAVES_DAY + 1, true);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, leaves_why(3600, CHANNELS_OP_SEND), POSTING_STAY_QUIET);
    posting_content_book_on_zone(&leaves_state, &leaves_head, &zone);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_QUIET);
    leaves_quiet(LEAVES_DAY + 1, false);
    leaves_quiet(LEAVES_DAY, true);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
}

static void t_leaves_when_it_was_handed_over_after_the_day_became_quiet(ctest_t *test) {
    const editorial_rule_cadence_set rhythm = {.channel = LEAVES_CHANNEL, .quiet_weekdays = LEAVES_WEEK};
    leaves_open();
    posting_content_book_on_cadence(&leaves_state, &leaves_head, &rhythm);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_QUIET);
    leaves_hand_over();
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
}

static void t_leaves_a_plan_made_after_the_quiet_day_is_younger_than_it(ctest_t *test) {
    static const unsigned char text[] = "Text";
    const editorial_post_drafted draft = {.post_id = {8}, .revision = 1, .text_bytes = 4, .channel = LEAVES_CHANNEL, .brand = 1, .lang = {'e', 'n'},
                                          .origin = EDITORIAL_ORIGIN_PERSON};
    const editorial_post_scheduled plan = {.post_id = {8}, .due_utc = LEAVES_LATE_EVENING, .revision = 1};
    const posting_last_look_date *date = &leaves_state.last_look.dates[0];
    memset(&leaves_state, 0, sizeof leaves_state);
    posting_content_book_on_draft(&leaves_state, &leaves_head, &draft, (ev_bytes){.bytes = text, .len = 4});
    posting_content_book_on_sched(&leaves_state, &leaves_head, &plan);
    leaves_quiet(LEAVES_DAY, true);
    CHECK(test, date->order > leaves_state.posts[0].order);
    posting_content_book_on_sched(&leaves_state, &leaves_head, &plan);
    CHECK(test, date->order < leaves_state.posts[0].order);
}

static void leaves_live(void) {
    const editorial_pub_live live = {.pub_id = {7}, .live_utc = LEAVES_LATE_EVENING, .person = 3, .channel = LEAVES_CHANNEL,
                                     .actor = EDITORIAL_PUB_ACTOR_PERSON};
    posting_content_book_on_plive(&leaves_state, &leaves_head, &live, (ev_bytes){0});
}

static void t_leaves_never_again_while_it_is_online(ctest_t *test) {
    const editorial_pub_follow_closed gone = {.pub_id = {7}, .post_id = {8}, .channel = LEAVES_CHANNEL, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    leaves_open();
    leaves_live();
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), 4u);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_PUBLISH_STEP), POSTING_STAY_ONLINE);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_EDIT), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_DELETE), POSTING_STAY_NOT);
    leaves_hand_over();
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_ONLINE);
    posting_content_book_on_closed(&leaves_state, &leaves_head, &gone);
    CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    leaves_hand_over();
    CHECK_EQ_U64(test, leaves_state.pubs[0].state, EDITORIAL_PUB_DUE_STATE);
}

static void t_leaves_at_the_ends_of_time(ctest_t *test) {
    static const int64_t ends[] = {INT64_MIN, -1, 0, INT64_MAX};
    const editorial_rule_zone_set zone = {.std_offset_s = LEAVES_ZONE_S, .dst_offset_s = LEAVES_ZONE_S, .dst_start_month = 3, .dst_end_month = 10};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        editorial_pub_due due = {.pub_id = {7}, .post_id = {8}, .due_utc = ends[index], .revision = 1, .channel = LEAVES_CHANNEL, .mode = 1};
        memset(&leaves_state, 0, sizeof leaves_state);
        posting_content_book_on_zone(&leaves_state, &leaves_head, &zone);
        posting_content_book_on_pdue(&leaves_state, &leaves_head, &due);
        CHECK_EQ_U64(test, leaves_why(0, CHANNELS_OP_SEND), POSTING_STAY_NOT);
    }
}

static void t_leaves_nothing_is_said_about_an_unknown_post(ctest_t *test) {
    const posting_content_call call = {.pub_id = leaves_pub, .time_us = INT64_MIN, .operation = CHANNELS_OP_SEND};
    static posting_content_view view;
    memset(&leaves_state, 0, sizeof leaves_state);
    CHECK_EQ_U64(test, posting_content_stays(&leaves_state, &call), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, posting_content_stays(NULL, &call), POSTING_STAY_NOT);
    CHECK(test, !posting_content_lookup_to_call(&leaves_state, &call, &view) && !posting_content_lookup_to_call(NULL, &call, &view));
    leaves_open();
    CHECK_EQ_U64(test, posting_content_stays(&leaves_state, &call), POSTING_STAY_NOT);
}

CTEST_SUITE("posting_content_leaves",
            {"every_first_send_and_no_change", t_leaves_every_first_send_and_no_change},
            {"within_the_limit_that_was_set", t_leaves_within_the_limit_that_was_set},
            {"while_the_channel_is_on", t_leaves_while_the_channel_is_on},
            {"while_the_channel_is_enabled_the_last_word_counts", t_leaves_while_the_channel_is_enabled_the_last_word_counts},
            {"unless_its_day_at_the_venue_became_quiet", t_leaves_unless_its_day_at_the_venue_became_quiet},
            {"when_it_was_handed_over_after_the_day_became_quiet", t_leaves_when_it_was_handed_over_after_the_day_became_quiet},
            {"a_plan_made_after_the_quiet_day_is_younger_than_it", t_leaves_a_plan_made_after_the_quiet_day_is_younger_than_it},
            {"never_again_while_it_is_online", t_leaves_never_again_while_it_is_online},
            {"at_the_ends_of_time", t_leaves_at_the_ends_of_time},
            {"nothing_is_said_about_an_unknown_post", t_leaves_nothing_is_said_about_an_unknown_post})
