#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/notices/tests/notice_words_bench.h"

enum { TYPED_REASONS = POSTING_ALERT_REASON_ATTENTION_MAX, TYPED_POSTS = 3 };

static const char TYPED_NUMBER[] = "77341";

static notice_words_bench typed_bench;

static void typed_seed(uint32_t num) {
    const posting_view_bench_pub_spec spec = {.num = num, .channel = NOTICE_BENCH_CHANNEL, .state = EDITORIAL_PUB_LIVE_STATE,
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    publications_book *book = posting_view_bench_pubs();
    uint32_t slot = book->count;
    publications_record *record = &book->records[slot];
    posting_view_bench_seed_pub(&spec);
    record->mode = EDITORIAL_MODE_API;
    record->due_utc = NOTICE_BENCH_START_S;
    record->is_number_typed = 1u;
    record->remote_id_bytes = sizeof TYPED_NUMBER - 1u;
    memcpy(book->remote_ids[slot], TYPED_NUMBER, sizeof TYPED_NUMBER - 1u);
}

static const char *typed_line(uint8_t kind, uint8_t reason) {
    notice_bench_open(&typed_bench);
    typed_seed(1u);
    (void)notice_bench_add(&typed_bench, 1u, kind, reason);
    return notice_bench_write(&typed_bench);
}

static uint32_t typed_kinds(ctest_t *test, uint8_t first, uint8_t last) {
    uint32_t hidden = 0u;
    for (uint8_t kind = first; kind <= last; kind++) {
        for (uint8_t reason = 0u; reason <= TYPED_REASONS; reason++) {
            const char *line = typed_line(kind, reason);
            CHECK(test, strstr(line, TYPED_NUMBER) == NULL && strstr(line, "old_message") == NULL);
            if (strstr(line, "whether the message that Simple knows is this post") == NULL) continue;
            CHECK(test, strstr(notice_bench_tool(&typed_bench), "whether message 77341 is this post") != NULL);
            hidden += 1u;
        }
    }
    return hidden;
}

static void t_notice_never_holds_the_number_of_a_message(ctest_t *test) {
    CHECK_EQ_U64(test, typed_kinds(test, 1u, POSTING_ALERT_MAX / 2u), 0u);
}

static void t_notice_of_a_later_kind_never_shows_the_number(ctest_t *test) {
    CHECK(test, typed_kinds(test, POSTING_ALERT_MAX / 2u + 1u, POSTING_ALERT_MAX) > 0u);
}

static void t_notice_a_lost_typed_message_is_not_called_gone(ctest_t *test) {
    CHECK(test, strstr(typed_line(POSTING_ALERT_POST_GONE, 0u),
                       ": a look did not find the message whose number was typed by hand or found by a look; the post may be online"
                       " under another number.") != NULL);
    CHECK(test, strstr(typed_bench.text, "no longer online") == NULL);
    notice_bench_open(&typed_bench);
    (void)notice_bench_add(&typed_bench, 1u, POSTING_ALERT_POST_GONE, 0u);
    CHECK(test, strstr(notice_bench_write(&typed_bench), ": the post is no longer online.") != NULL);
}

static void t_notice_of_a_possible_match_has_no_number_and_no_text(ctest_t *test) {
    const char *row;
    notice_bench_open(&typed_bench);
    typed_seed(1u);
    posting_view_bench_pubs()->records[0].is_number_found = 1u;
    (void)notice_bench_add(&typed_bench, 1u, POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_POSSIBLE);
    row = notice_bench_tool(&typed_bench);
    CHECK(test, strstr(row, "changes nor deletes it; this post has changed since message=77341 begins=\"") != NULL);
    CHECK(test, strstr(row, " do=look whether message 77341 is this post: ") != NULL);
    CHECK(test, strstr(notice_bench_write(&typed_bench), "nor deletes it; this post has changed since."
                        " Next: look whether the message that Simple knows is this post: ") != NULL);
    CHECK(test, strstr(typed_bench.text, TYPED_NUMBER) == NULL && strstr(typed_bench.text, "begins") == NULL);
}

static void t_notice_an_old_post_left_online_has_no_number(ctest_t *test) {
    pub_follow_action *action;
    notice_bench_open(&typed_bench);
    typed_seed(1u);
    action = &posting_view_bench_follow()->actions[0];
    *action = (pub_follow_action){.channel = NOTICE_BENCH_CHANNEL, .status = PUB_FOLLOW_STATUS_MANUAL,
                                  .reason = EDITORIAL_FOLLOW_ALERT_CHANGED};
    posting_view_bench_id(action->pub_id, 0x30u, 1u);
    posting_view_bench_id(action->post_id, 0x10u, 1u);
    posting_view_bench_follow()->action_count = 1u;
    (void)notice_bench_add(&typed_bench, 1u, POSTING_ALERT_PUB_ATTENTION, EDITORIAL_FOLLOW_ALERT_CHANGED);
    CHECK(test, strstr(notice_bench_tool(&typed_bench), "so the new text was not sent old_message=77341") != NULL);
    CHECK(test, strstr(notice_bench_write(&typed_bench), "so the new text was not sent. Next: ") != NULL);
    CHECK(test, strstr(typed_bench.text, TYPED_NUMBER) == NULL);
}

static void t_notice_says_what_a_look_found(ctest_t *test) {
    posting_alert_record *record;
    notice_bench_open(&typed_bench);
    record = notice_bench_add(&typed_bench, 1u, POSTING_ALERT_LOOK_FAILED, CHANNELS_ALERT_LOOK_FAILED);
    memset(record->post_id, 0, sizeof record->post_id);
    CHECK(test, strstr(notice_bench_write(&typed_bench),
                       "test_a: for about a day no live post of this channel could be looked at. Next: look yourself whether") == typed_bench.text);
    CHECK(test, strstr(typed_line(POSTING_ALERT_NOT_SEEN, CHANNELS_ALERT_NOT_SEEN),
                       ": the channel took the post, but no look has seen it online yet. Next: look at the channel: ") != NULL);
    CHECK(test, strstr(typed_line(POSTING_ALERT_REJECTED_AFTER, CHANNELS_ALERT_REJECTED_AFTER),
                       ": the channel rejected the post after it had taken it. Next: ") != NULL);
}

static void t_notice_waiting_posts_are_one_line_however_often_looked(ctest_t *test) {
    notice_bench_open(&typed_bench);
    for (uint16_t num = 1u; num <= TYPED_POSTS; num++) {
        posting_alert_record *record = notice_bench_add(&typed_bench, num, POSTING_ALERT_PUB_WAIT, EDITORIAL_WAIT_UNKNOWN);
        record->total = num;
        record->last_us += (int64_t)num * 3600 * 1000000;
    }
    CHECK(test, strstr(notice_bench_write(&typed_bench), "test_a, 3 posts, ") == typed_bench.text);
    CHECK(test, strstr(typed_bench.text, "Simple looked") == NULL);
}

CTEST_SUITE("notice_words_typed",
            {"never_holds_the_number_of_a_message", t_notice_never_holds_the_number_of_a_message},
            {"of_a_later_kind_never_holds_the_number", t_notice_of_a_later_kind_never_shows_the_number},
            {"a_lost_typed_message_is_not_called_gone", t_notice_a_lost_typed_message_is_not_called_gone},
            {"of_a_possible_match_has_no_number_and_no_text", t_notice_of_a_possible_match_has_no_number_and_no_text},
            {"an_old_post_left_online_has_no_number", t_notice_an_old_post_left_online_has_no_number},
            {"says_what_a_look_found", t_notice_says_what_a_look_found},
            {"waiting_posts_are_one_line_however_often_looked", t_notice_waiting_posts_are_one_line_however_often_looked})
