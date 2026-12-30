#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench held_bench;

static void held_open(ctest_t *test, editorial_posting_answered *answer, uint8_t action) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    posting_view_bench_post_spec first = {.num = 1u, .channel = 1u, .state = EDITORIAL_POST_APPROVED_STATE,
                                          .text = "Approved post", .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                          .event_start_utc = 1781524800};
    posting_view_bench_post_spec second = {.num = 2u, .channel = 1u, .state = EDITORIAL_POST_DRAFT,
                                           .text = "Draft post", .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                           .event_start_utc = 1781524800};
    memset(answer, 0, sizeof *answer);
    answer->call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer->call.address = (call_address){.system = 1u, .slot = 1u};
    answer->action = action;
    answer->outcome = 1u;
    posting_view_bench_id(answer->event_id, 0x20u, 1u);
    CHECK(test, posting_view_bench_open(&held_bench));
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_bench_seed_post(&first);
    posting_view_bench_seed_post(&second);
    memcpy(posting_view_bench_posts()->entries[0].event_id, answer->event_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_posts()->entries[1].event_id, answer->event_id, EDITORIAL_ID_BYTES);
}

static void t_where_shows_held_publication_with_counts(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WHERE);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "state=held reason=held for the week's batch: 1 of 2 approved") != NULL);
}

static void held_move_event(int64_t start_utc) {
    for (uint32_t slot = 0u; slot < 2u; slot++) posting_view_bench_posts()->entries[slot].event_start_utc = start_utc;
}

static void t_waiting_shows_held_publication_with_counts(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WAITING);
    held_move_event(1800100000);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "state=held action=show post_id=10000000000000000000000000000002 do=this post is approved already"
                                            " and waits for post 10000000000000000000000000000002: do first what its own row says, or withdraw it"
                                            " reason=held for the week's batch: 1 of 2 approved") != NULL);
    CHECK(test, strstr(held_bench.rendered, "waiting: 2") != NULL);
}

static void t_waiting_names_the_first_of_several_missing_posts(ctest_t *test) {
    posting_view_bench_post_spec third = {.num = 3u, .channel = 1u, .state = EDITORIAL_POST_STALE_STATE, .text = "Stale post",
                                          .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = 1800099000};
    posting_view_bench_post_spec elsewhere = {.num = 4u, .channel = 2u, .state = EDITORIAL_POST_DRAFT, .text = "Another channel",
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US, .event_start_utc = 1800098000};
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WAITING);
    held_move_event(1800100000);
    posting_view_bench_seed_post(&third);
    posting_view_bench_seed_post(&elsewhere);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, " post_id=10000000000000000000000000000003 do=this post is approved already and waits for 2 other"
                                            " posts of the week, first for post 10000000000000000000000000000003: do first what its own row"
                                            " says, or withdraw it"
                                            " reason=held for the week's batch: 1 of 3 approved") != NULL);
    CHECK(test, strstr(held_bench.rendered, "state=held action=edit ") != NULL);
    answer.action = POSTING_TOOL_WAITING_ALL;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "held_batches count=1") != NULL);
    CHECK(test, strstr(strstr(held_bench.rendered, "held_batches"), "action=edit post_id=10000000000000000000000000000003") != NULL);
}

static void t_waiting_leads_to_the_own_row_of_a_missing_post_without_a_text(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WAITING);
    held_move_event(1800100000);
    posting_view_bench_posts()->entries[1].text_bytes = 0;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "state=held action=edit post_id=10000000000000000000000000000002 do=this post is approved already"
                                            " and waits for post 10000000000000000000000000000002: do first what its own row says, or withdraw it"
                                            " reason=held for the week's batch: 1 of 2 approved") != NULL);
    CHECK(test, strstr(held_bench.rendered, "post 10000000000000000000000000000002 ") != NULL);
    CHECK(test, strstr(held_bench.rendered, "approve that one") == NULL);
}

static void held_seed_not_found(uint32_t slot) {
    const posting_view_bench_pub_spec spec = {.num = slot + 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    pub_follow_state *follow = posting_view_bench_follow();
    posting_alert_record *alert = &posting_view_bench_alerts()->records[slot];
    const uint8_t *pub_id = posting_view_bench_pubs()->records[slot].pub_id;
    posting_view_bench_seed_pub(&spec);
    follow->actions[slot] = (pub_follow_action){.channel = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                                .status = PUB_FOLLOW_STATUS_FAILED, .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    follow->marks[slot] = (pub_follow_mark){.channel = 1u, .used = 1u, .state = PUB_FOLLOW_MARK_SEEN};
    *alert = (posting_alert_record){.active = 1u, .kind = POSTING_ALERT_PUB_ATTENTION, .channel = 1u,
                                    .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    memcpy(follow->actions[slot].pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(follow->marks[slot].pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert->subject, pub_id, EDITORIAL_ID_BYTES);
    follow->action_count = slot + 1u;
    follow->mark_count = slot + 1u;
}

static void t_waiting_all_answers_with_forty_messages_not_found(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WAITING_ALL);
    held_seed_not_found(0u);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "seen_not_found pub_id=") != NULL);
    CHECK(test, strstr(held_bench.rendered, "seen_not_found more=") == NULL);
    for (uint32_t slot = 1u; slot < 40u; slot++) held_seed_not_found(slot);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "seen_not_found more=39 action=waiting\n") != NULL);
}

static void held_expect(ctest_t *test, const editorial_posting_answered *answer, const char *tail, const char *words) {
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, answer, tail, answer->tail_bytes), EVTEST_OK);
    CHECK_EQ_STR(test, held_bench.rendered, words);
}

static void held_ask_about(editorial_posting_answered *answer, uint32_t num) {
    posting_view_bench_id(answer->post_id, 0x10u, num);
    answer->revision = 1u;
    held_move_event(1800100000);
}

static void t_schedule_says_what_the_batch_does(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_SCHEDULE);
    held_ask_about(&answer, 1u);
    answer.period_to_utc = 1800100000;
    held_expect(test, &answer, NULL,
                "Nothing changed: this post stays held for the week's batch: 1 of 2 approved, goes out at the latest on"
                " Saturday, 16 January 2027 at 11:46. To send this post on its own, call schedule with at \"YYYY-MM-DD"
                " HH:MM\" or \"now\".\n");
    answer.period_to_utc = 0;
    answer.period_from_utc = 1800000000;
    answer.count = 1u;
    held_expect(test, &answer, NULL,
                "It leaves the week's batch; the other approved posts of that week still wait.\n"
                "Scheduled post 10000000000000000000000000000001 revision=1 ch=1 due_utc=1800000000\n");
}

static void t_approve_says_what_the_batch_does(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_APPROVE);
    held_ask_about(&answer, 2u);
    held_expect(test, &answer, NULL,
                "Approved post 10000000000000000000000000000002 revision=1; not planned: the week's batch is over and no"
                " free time is left before the start; to send it now, call schedule with at \"now\"\n");
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    held_expect(test, &answer, NULL,
                "Approved post 10000000000000000000000000000002 revision=1; held for the week's batch: 1 of 2 approved,"
                " goes out at the latest on Saturday, 16 January 2027 at 11:46\n");
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 0u), RULES_OK);
    held_expect(test, &answer, NULL, "Approved post 10000000000000000000000000000002 revision=1\n");
}

static void t_approve_period_says_it_for_each_post(ctest_t *test) {
    static const char TAIL[] = "10000000000000000000000000000001 1 0\n10000000000000000000000000000002 1 0\n"
                               "10000000000000000000000000000003 0 1\n";
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 1u, .channel = 1u, .pref_hour = 9u};
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_APPROVE_PERIOD);
    held_ask_about(&answer, 2u);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_view_bench_rules(), &rhythm), RULES_OK);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    answer.count = 2u;
    answer.refused_count = 1u;
    answer.tail_bytes = sizeof TAIL - 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, TAIL, answer.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "1 approved; planned for Saturday, 16 January 2027 at 09:00\n") != NULL);
    CHECK(test, strstr(held_bench.rendered, "2 approved; planned for Friday, 15 January 2027 at 09:00\n") != NULL);
    CHECK(test, strstr(held_bench.rendered, "3 refused: ") != NULL);
}

enum { PERIOD_ROW_BYTES = 38 };

static void period_seed_changed(char *tail, uint32_t count) {
    static const char refused[] = " 0 54\n";
    for (uint32_t index = 0; index < count; index++) {
        char *row = tail + (size_t)index * PERIOD_ROW_BYTES;
        posting_content_post *post = &posting_view_bench_content()->posts[index];
        post->used = 1;
        post->channel = 1;
        post->text_bytes = 1;
        post->text[0] = 'a';
        post->revision = 1;
        post->state = EDITORIAL_POST_STALE_STATE;
        post->lost_why = POSTING_APPROVAL_SETUP_CHANGED;
        post->setup.marks = POSTING_ROUTE_BASE_CHANGED | POSTING_ROUTE_PREFIX_CHANGED | POSTING_ROUTE_ZONE_CHANGED;
        posting_view_bench_id(post->post_id, 0x10u, index + 1u);
        posting_approval_mark_no_event(post->event_id);
        posting_view_bench_hex(post->post_id, EDITORIAL_ID_BYTES, row);
        memcpy(row + 32u, refused, sizeof refused);
    }
}

static void t_approve_period_names_every_changed_setting(ctest_t *test) {
    static const char WORDS[] = " refused: after this post was approved, the picture folder was changed; the prefix of this channel's"
                                " picture addresses was changed; the time zone was changed. approve_period does not take such a post:"
                                " call show, then approve it on its own.\n";
    static char tail[POSTING_VIEW_INLINE_MAX * 40];
    editorial_posting_answered answer;
    const unsigned char *list = NULL;
    uint32_t list_bytes = 0;
    held_open(test, &answer, POSTING_TOOL_APPROVE_PERIOD);
    answer.refused_count = 1u;
    period_seed_changed(tail, 1);
    answer.tail_bytes = PERIOD_ROW_BYTES;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, tail, answer.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, WORDS) != NULL && strstr(held_bench.rendered, "list_blob") == NULL);
    answer.refused_count = POSTING_VIEW_INLINE_MAX;
    period_seed_changed(tail, POSTING_VIEW_INLINE_MAX);
    answer.tail_bytes = PERIOD_ROW_BYTES * POSTING_VIEW_INLINE_MAX;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, tail, answer.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "list_blob: ") != NULL && strstr(held_bench.rendered, WORDS) == NULL);
    CHECK(test, posting_view_bench_blob(&held_bench, &list, &list_bytes));
    CHECK_EQ_U64(test, list_bytes, POSTING_VIEW_INLINE_MAX * (32u + sizeof WORDS - 1u));
}

static void t_approve_period_names_an_older_message_that_came(ctest_t *test) {
    static const char WORDS[] = " refused: this text was approved as a new post, and then an older message of this post turned out to be online."
                                " approve_period does not take such a post: call show, then approve it on its own.\n";
    char tail[PERIOD_ROW_BYTES + 1];
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_APPROVE_PERIOD);
    answer.refused_count = 1u;
    period_seed_changed(tail, 1);
    posting_view_bench_content()->posts[0].lost_why = POSTING_APPROVAL_OLD_CAME;
    answer.tail_bytes = PERIOD_ROW_BYTES;
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, tail, answer.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, WORDS) != NULL);
}

CTEST_SUITE("posting_view_held",
            {"approve_period_names_an_older_message_that_came", t_approve_period_names_an_older_message_that_came},
            {"waiting_leads_to_the_own_row_of_a_missing_post_without_a_text",
             t_waiting_leads_to_the_own_row_of_a_missing_post_without_a_text},
            {"approve_period_names_every_changed_setting", t_approve_period_names_every_changed_setting},
            {"schedule_says_what_the_batch_does", t_schedule_says_what_the_batch_does},
            {"approve_says_what_the_batch_does", t_approve_says_what_the_batch_does},
            {"approve_period_says_it_for_each_post", t_approve_period_says_it_for_each_post},
            {"waiting_all_answers_with_forty_messages_not_found", t_waiting_all_answers_with_forty_messages_not_found},
            {"where_shows_held_publication_with_counts", t_where_shows_held_publication_with_counts},
            {"waiting_names_the_first_of_several_missing_posts", t_waiting_names_the_first_of_several_missing_posts},
            {"waiting_shows_held_publication_with_counts", t_waiting_shows_held_publication_with_counts})
