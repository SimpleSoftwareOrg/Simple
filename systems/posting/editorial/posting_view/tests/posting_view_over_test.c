#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { OVER_NOW = 1800000000, OVER_DAY = 86400, OVER_CHANNEL = 2, OVER_SHOW = 1 };

static posting_view_bench over_bench;

static void over_post(uint32_t num, uint8_t state, int64_t start_after_s) {
    posting_view_bench_post_spec spec = {.num = num, .channel = OVER_CHANNEL, .state = state, .text = "Post",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US + num,
                                         .event_start_utc = OVER_NOW + start_after_s};
    posting_view_bench_seed_post(&spec);
}

static void over_alert(uint32_t num, uint8_t kind, uint8_t reason) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->reason = reason;
    record->channel = OVER_CHANNEL;
    record->count = 1u;
    record->limit_s = 21600u;
    record->due_utc = OVER_NOW - OVER_DAY;
    record->last_us = POSTING_VIEW_BENCH_BASE_US;
    posting_view_bench_id(record->subject, 0x10u, num);
    posting_view_bench_id(record->post_id, 0x10u, num);
}

static void over_missed(uint32_t num, uint8_t reason, int64_t start_after_s) {
    over_post(num, EDITORIAL_POST_SCHEDULED_STATE, start_after_s);
    over_alert(num, POSTING_ALERT_POST_MISSED, reason);
}

static const char *over_read(ctest_t *test, uint8_t action, uint32_t num) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = action, .outcome = 1, .has_blob = 1, .count = 16u};
    posting_view_bench_id(ans.post_id, 0x10u, num);
    posting_view_bench_id(ans.event_id, 0x20u, num);
    CHECK_EQ_I64(test, posting_view_bench_render(&over_bench, &ans, NULL, 0), EVTEST_OK);
    return over_bench.rendered;
}

static bool over_says(ctest_t *test, uint8_t action, uint32_t num, const char *words) {
    return strstr(over_read(test, action, num), words) != NULL;
}

static void t_view_over_drafts_leave_every_list(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_post(1u, EDITORIAL_POST_DRAFT, -OVER_DAY);
    over_alert(1u, POSTING_ALERT_DRAFT_WAIT, 0u);
    over_post(2u, EDITORIAL_POST_STALE_STATE, -OVER_DAY);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 0\n"));
    CHECK(test, over_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 0 dropped=0\n"));
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "drafts count=0 "));
    posting_view_bench_posts()->entries[0].event_start_utc = OVER_NOW + 1;
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 1\n"));
    CHECK(test, over_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 1 dropped=0\n"));
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "drafts count=1 "));
}

static void t_view_begun_event_takes_its_drafts_out(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_post(1u, EDITORIAL_POST_DRAFT, 0);
    over_alert(1u, POSTING_ALERT_DRAFT_WAIT, 0u);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 0\n"));
    CHECK(test, over_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 0 dropped=0\n"));
    CHECK(test, over_says(test, OVER_SHOW, 1u, "do: the event has begun, nothing to do\n"));
    CHECK(test, over_says(test, POSTING_TOOL_WHERE, 1u, " do=the event has begun, nothing to do"));
}

static void t_view_begun_event_keeps_the_text_a_person_approved(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_STALE_STATE};
    for (size_t index = 0; index < sizeof STATES / sizeof STATES[0]; index++) {
        CHECK(test, posting_view_bench_open(&over_bench));
        over_post(1u, STATES[index], 0);
        posting_view_bench_posts()->entries[0].wanted_revision = posting_view_bench_posts()->entries[0].revision;
        CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, " reason=not sent: the event has begun action=none do=nothing, this row ends with the event"));
        CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "event_begun count=1 "));
        posting_view_bench_posts()->entries[0].event_start_utc = OVER_NOW - 3 * OVER_DAY;
        CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 0\n"));
    }
}

static void t_view_begun_event_has_a_group_of_its_own(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_missed(1u, MISSED_WORDS_LATE, -60);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "event_begun count=1 "));
}

static void t_view_over_posts_still_say_what_became_of_them(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_missed(1u, MISSED_WORDS_CHANNEL_OFF, -3 * OVER_DAY);
    CHECK(test, over_says(test, OVER_SHOW, 1u, "not sent: the channel was switched off; it was more than 6 h late"));
    CHECK(test, over_says(test, OVER_SHOW, 1u, "do: the event is over, nothing to do\n"));
    CHECK(test, over_says(test, POSTING_TOOL_WHERE, 1u, " do=the event is over, nothing to do"));
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 0\n"));
    CHECK(test, !over_says(test, OVER_SHOW, 1u, "To post it after all"));
    over_post(2u, EDITORIAL_POST_DRAFT, -3 * OVER_DAY);
    CHECK(test, over_says(test, OVER_SHOW, 2u, "do: the event is over, nothing to do\n"));
    CHECK(test, over_says(test, POSTING_TOOL_WHERE, 2u, " do=the event is over, nothing to do"));
}

static void t_view_begun_event_gives_no_refused_advice(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_missed(1u, MISSED_WORDS_LATE, -60);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 1\n"));
    CHECK(test, strstr(over_bench.rendered, "the event has begun, nothing to do") != NULL);
    CHECK(test, strstr(over_bench.rendered, "action=schedule") == NULL);
    CHECK(test, over_says(test, POSTING_TOOL_ALERTS, 0u, "the event has begun, nothing to do"));
    CHECK(test, strstr(over_bench.rendered, "action=schedule") == NULL);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "posts_missed count=0 "));
    posting_view_bench_posts()->entries[0].event_start_utc = OVER_NOW + 60;
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "action=schedule"));
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "posts_missed count=1 "));
}

static void t_view_old_posts_of_a_channel_are_one_line(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    for (uint32_t num = 1u; num <= 7u; num++) over_missed(num, MISSED_WORDS_CHANNEL_OFF, -3 * OVER_DAY);
    CHECK(test, over_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 1 dropped=0\nalert kind=posts_not_sent channel=2 "));
    CHECK(test, strstr(over_bench.rendered, " reason=7 approved posts were not sent, ") != NULL);
    CHECK(test, strstr(over_bench.rendered, "kind=post_missed") == NULL);
}

static void over_pub(uint32_t num, uint8_t state) {
    posting_view_bench_pub_spec spec = {.num = num, .channel = OVER_CHANNEL, .state = state,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_pub(&spec);
}

static void t_view_over_posts_that_may_have_left_stay(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&over_bench));
    over_post(1u, EDITORIAL_POST_SCHEDULED_STATE, -3 * OVER_DAY);
    over_pub(1u, EDITORIAL_PUB_UNKNOWN_STATE);
    over_post(2u, EDITORIAL_POST_SCHEDULED_STATE, -3 * OVER_DAY);
    over_pub(2u, EDITORIAL_PUB_WAITS_PERSON_STATE);
    over_post(3u, EDITORIAL_POST_SCHEDULED_STATE, -3 * OVER_DAY);
    over_pub(3u, EDITORIAL_PUB_FAILED_STATE);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 2\n"));
    CHECK(test, strstr(over_bench.rendered, "state=unknown") != NULL);
    CHECK(test, over_says(test, POSTING_TOOL_WAITING_ALL, 0u, "unknown count=1 "));
}

static void t_view_held_posts_stand_with_their_event(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    const char *held;
    const char *later;
    CHECK(test, posting_view_bench_open(&over_bench));
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    over_post(1u, EDITORIAL_POST_DRAFT, OVER_DAY);
    over_post(2u, EDITORIAL_POST_APPROVED_STATE, 10800);
    for (uint32_t slot = 0; slot < 2u; slot++) posting_view_bench_posts()->entries[slot].channel = 1u;
    held = strstr(over_read(test, POSTING_TOOL_WAITING, 0u), "state=held");
    later = strstr(over_bench.rendered, "state=draft");
    CHECK(test, held != NULL && later != NULL && held < later);
}

CTEST_SUITE("posting_view_over",
            {"drafts_leave_every_list", t_view_over_drafts_leave_every_list},
            {"posts_still_say_what_became_of_them", t_view_over_posts_still_say_what_became_of_them},
            {"begun_event_takes_its_drafts_out", t_view_begun_event_takes_its_drafts_out},
            {"begun_event_keeps_the_text_a_person_approved", t_view_begun_event_keeps_the_text_a_person_approved},
            {"begun_event_has_a_group_of_its_own", t_view_begun_event_has_a_group_of_its_own},
            {"begun_event_gives_no_refused_advice", t_view_begun_event_gives_no_refused_advice},
            {"old_posts_of_a_channel_are_one_line", t_view_old_posts_of_a_channel_are_one_line},
            {"posts_that_may_have_left_stay", t_view_over_posts_that_may_have_left_stay},
            {"held_posts_stand_with_their_event", t_view_held_posts_stand_with_their_event})
