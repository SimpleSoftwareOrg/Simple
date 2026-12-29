#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { VIEW_MSG_BASE_SEC = 1800000000, VIEW_MSG_UNEXPECTED_SCREEN = 7, VIEW_MSG_FIRST_SITE = 60000, VIEW_MSG_STOPS = 20, VIEW_MSG_POST_TAG = 0x10,
       VIEW_MSG_RUN_TAG = 0x50 };

static posting_view_bench view_msg_bench;
static char view_msg_first[POSTING_VIEW_BENCH_TEXT_MAX];
static char view_msg_second[POSTING_VIEW_BENCH_TEXT_MAX];

static editorial_posting_answered view_msg_answer(void) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING_ALL, .outcome = 1u};
    return answer;
}

static void view_msg_copy(char *dest, const char *source) {
    memcpy(dest, source, strlen(source) + 1u);
}

static void t_owner_sees_messages_group_with_last_summary_counts(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    mail_waiting_for_posting first = {.oldest_received_utc = VIEW_MSG_BASE_SEC - 125,
                                  .waiting_count = 7u, .replies_pending_count = 3u};
    mail_waiting_for_posting second = {.oldest_received_utc = VIEW_MSG_BASE_SEC - 50,
                                   .waiting_count = 2u, .replies_pending_count = 0u};
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK(test, posting_view_bench_seed_owner(1u, "owner@example.test"));
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &first));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_msg_bench.rendered,
                       "messages count=7 oldest_age_s=125 action=inbox_waiting\n") != NULL);
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &second));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_msg_bench.rendered,
                       "messages count=2 oldest_age_s=50 action=inbox_waiting\n") != NULL);
    CHECK(test, strstr(view_msg_bench.rendered, "count=7 oldest_age_s=125") == NULL);
}

static void t_owner_without_summary_sees_zero_messages(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK(test, posting_view_bench_seed_owner(1u, "owner@example.test"));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_msg_bench.rendered,
                       "messages count=0 oldest_age_s=0 action=none\n") != NULL);
}

static void t_non_owner_answer_is_byte_identical_without_summary(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    mail_waiting_for_posting summary = {.oldest_received_utc = VIEW_MSG_BASE_SEC - 30,
                                    .waiting_count = 4u, .replies_pending_count = 1u};
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    view_msg_copy(view_msg_first, view_msg_bench.rendered);
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &summary));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    view_msg_copy(view_msg_second, view_msg_bench.rendered);
    CHECK_EQ_STR(test, view_msg_first, view_msg_second);
    CHECK(test, strstr(view_msg_second, "messages") == NULL);
}

static void t_invalid_summary_is_ignored(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    mail_waiting_for_posting good = {.oldest_received_utc = VIEW_MSG_BASE_SEC - 10,
                                 .waiting_count = 1u, .replies_pending_count = 0u};
    mail_waiting_for_posting too_many = {.oldest_received_utc = VIEW_MSG_BASE_SEC - 20,
                                     .waiting_count = MAIL_WAITING_MESSAGES_MAX + 1u, .replies_pending_count = 0u};
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK(test, posting_view_bench_seed_owner(1u, "owner@example.test"));
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &good));
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &too_many));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_msg_bench.rendered,
                       "messages count=1 oldest_age_s=10 action=inbox_waiting\n") != NULL);
}

static void view_msg_seed_full_tables(void) {
    for (uint32_t num = 1u; num <= 2048u; num++) {
        posting_view_bench_post_spec post_spec = {.num = num, .channel = 1, .state = 1, .text = "Post",
                                                  .stamp_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num * 1000000};
        posting_view_bench_seed_post(&post_spec);
    }
    for (uint32_t num = 1u; num <= 4096u; num++) {
        posting_view_bench_pub_spec wait = {.num = num, .channel = 1, .state = 6, .reason = 2,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num * 1000000};
        posting_view_bench_seed_pub(&wait);
    }
}

static void view_msg_check_size_bound(ctest_t *test) {
    CHECK(test, view_msg_bench.rendered_len > 0u);
    CHECK(test, view_msg_bench.rendered_len <= POSTING_VIEW_REPLY_MAX);
    CHECK(test, strstr(view_msg_bench.rendered, "messages count=1024 oldest_age_s=") != NULL);
    CHECK(test, strstr(view_msg_bench.rendered, "action=inbox_waiting") != NULL);
    CHECK(test, strstr(view_msg_bench.rendered, "list_blob") == NULL);
    CHECK(test, strstr(view_msg_bench.rendered, "drafts count=2048") != NULL);
    CHECK(test, strstr(view_msg_bench.rendered, "publications_wait count=4096") != NULL);
}

static void t_size_bound_with_full_tables_and_max_summary(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    mail_waiting_for_posting summary = {.oldest_received_utc = 0,
                                    .waiting_count = MAIL_WAITING_MESSAGES_MAX,
                                    .replies_pending_count = MAIL_WAITING_REPLIES_MAX};
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK(test, posting_view_bench_seed_owner(1u, "owner@example.test"));
    view_msg_seed_full_tables();
    CHECK(test, posting_view_bench_fold_summary(&view_msg_bench, &summary));
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    view_msg_check_size_bound(test);
}

static void view_msg_seed_stops(uint32_t count) {
    posting_alerts_state *alerts = posting_view_bench_alerts();
    for (uint32_t num = 1u; num <= count; num++) {
        posting_view_bench_post_spec post = {.num = num, .channel = 1, .state = 1, .text = "Post", .stamp_us = POSTING_VIEW_BENCH_BASE_US};
        posting_alert_record *record = &alerts->records[num - 1u];
        posting_view_bench_seed_post(&post);
        *record = (posting_alert_record){.kind = POSTING_ALERT_DESK_STOPPED, .reason = VIEW_MSG_UNEXPECTED_SCREEN, .active = 1u, .count = 1u,
                                         .site_id = (uint16_t)(VIEW_MSG_FIRST_SITE + num), .first_us = POSTING_VIEW_BENCH_BASE_US};
        posting_view_bench_id(record->post_id, VIEW_MSG_POST_TAG, num);
        posting_view_bench_id(record->subject, VIEW_MSG_RUN_TAG, num);
    }
}

static uint32_t view_msg_count(const char *words) {
    uint32_t found = 0u;
    for (const char *place = strstr(view_msg_bench.rendered, words); place != NULL; place = strstr(place + 1, words)) found += 1u;
    return found;
}

static void t_twenty_stopped_desk_runs_are_answered(ctest_t *test) {
    editorial_posting_answered answer = view_msg_answer();
    CHECK(test, posting_view_bench_open(&view_msg_bench));
    CHECK(test, posting_view_bench_seed_owner(1u, "owner@example.test"));
    view_msg_seed_stops(VIEW_MSG_STOPS);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_msg_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strncmp(view_msg_bench.rendered, "waiting_all:\n", sizeof "waiting_all:\n" - 1u) == 0);
    CHECK(test, strstr(view_msg_bench.rendered, "drafts count=20 ") != NULL);
    CHECK_EQ_U64(test, view_msg_count("needs_person site="), POSTING_VIEW_INLINE_MAX);
    CHECK_EQ_U64(test, view_msg_count(" do=Inspect the unexpected screen or popup at the console and clear the stop.\n"), POSTING_VIEW_INLINE_MAX);
    CHECK(test, strstr(view_msg_bench.rendered, "needs_person_more=4\n") != NULL);
}

CTEST_SUITE("posting_view_messages",
            {"owner_sees_messages_group_with_last_summary_counts",
             t_owner_sees_messages_group_with_last_summary_counts},
            {"owner_without_summary_sees_zero_messages", t_owner_without_summary_sees_zero_messages},
            {"non_owner_answer_is_byte_identical_without_summary",
             t_non_owner_answer_is_byte_identical_without_summary},
            {"invalid_summary_is_ignored", t_invalid_summary_is_ignored},
            {"size_bound_with_full_tables_and_max_summary", t_size_bound_with_full_tables_and_max_summary},
            {"twenty_stopped_desk_runs_are_answered", t_twenty_stopped_desk_runs_are_answered})
