#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"

static const char *const WHEN_FULL_TIME = "2026-06-11 20:15";

static void open_with_limit(ctest_t *test, uint16_t limit) {
    rules_cadence_set rhythm = {.lead_s = 86400, .max_per_day = limit, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                .pref_hour = 18};
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&rhythm));
}

static schedule_choice_bench_post planned(uint8_t tag, uint8_t day) {
    return (schedule_choice_bench_post){.due_utc = schedule_choice_bench_utc(2026, 6, day, 1500u), .post_tag = tag,
                                     .event_tag = tag, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                     .state = EDITORIAL_POST_SCHEDULED_STATE};
}

static void t_one_below_the_limit_is_free(ctest_t *test) {
    schedule_choice_bench_post first = planned(2u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 2u);
    CHECK(test, schedule_choice_bench_add_post(&first));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static void t_exactly_at_the_limit_is_full(ctest_t *test) {
    schedule_choice_bench_post first = planned(2u, 11u);
    schedule_choice_bench_post second = planned(3u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 2u);
    CHECK(test, schedule_choice_bench_add_post(&first));
    CHECK(test, schedule_choice_bench_add_post(&second));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    CHECK_EQ_U64(test, answer.day_posts, 2);
    CHECK_EQ_U64(test, answer.day_limit, 2);
    CHECK_EQ_U64(test, answer.has_next, 1);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 12, 1500u));
}

static void t_now_on_a_full_day_is_refused(ctest_t *test) {
    schedule_choice_bench_post today = planned(2u, 10u);
    posting_when_answer answer;
    open_with_limit(test, 1u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK(test, schedule_choice_bench_add_post(&today));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    CHECK_EQ_U64(test, answer.now_works, 0);
}

static void t_own_time_other_channel_and_draft_do_not_count(ctest_t *test) {
    schedule_choice_bench_post own = planned(1u, 11u);
    schedule_choice_bench_post other = planned(2u, 11u);
    schedule_choice_bench_post approved = planned(3u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 1u);
    other.channel = SCHEDULE_CHOICE_BENCH_OTHER;
    approved.state = EDITORIAL_POST_APPROVED_STATE;
    CHECK(test, schedule_choice_bench_add_post(&own));
    CHECK(test, schedule_choice_bench_add_post(&other));
    CHECK(test, schedule_choice_bench_add_post(&approved));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static void t_sent_posts_count_once_and_failed_ones_do_not(ctest_t *test) {
    schedule_choice_bench_post sent = planned(2u, 11u);
    schedule_choice_bench_post failed = planned(3u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 2u);
    CHECK(test, schedule_choice_bench_add_post(&sent));
    sent.state = EDITORIAL_PUB_LIVE_STATE;
    failed.state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, schedule_choice_bench_add_sent(&sent));
    CHECK(test, schedule_choice_bench_add_sent(&failed));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    open_with_limit(test, 1u);
    CHECK(test, schedule_choice_bench_add_sent(&sent));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
}

static void t_planned_post_whose_sending_failed_does_not_count(ctest_t *test) {
    schedule_choice_bench_post failed = planned(3u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 1u);
    CHECK(test, schedule_choice_bench_add_post(&failed));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    failed.state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, schedule_choice_bench_add_sent(&failed));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static bool fold_fact(uint16_t kind, const void *fact, uint32_t bytes) {
    ev_head head = {.kind = kind, .len = bytes, .seq = 1u};
    return schedule_fold(schedule_choice_bench_schedule(), &head, fact);
}

static bool fold_planned(const schedule_choice_bench_post *post) {
    editorial_post_approved approved = {.revision = 1u, .person = 1u, .content_hash = {1u}};
    editorial_post_scheduled planned_fact = {.due_utc = post->due_utc, .revision = 1u, .channel = post->channel};
    approved.post_id[0] = post->post_tag;
    planned_fact.post_id[0] = post->post_tag;
    return fold_fact(EDITORIAL_POST_APPROVED, &approved, sizeof approved) &&
           fold_fact(EDITORIAL_POST_SCHEDULED, &planned_fact, sizeof planned_fact);
}

static void t_missed_post_does_not_count(ctest_t *test) {
    schedule_choice_bench_post missed = planned(2u, 11u);
    schedule_missed_item item = {.due_utc = missed.due_utc, .revision = 1u, .channel = missed.channel};
    posting_when_answer answer;
    open_with_limit(test, 1u);
    item.post_id[0] = missed.post_tag;
    CHECK(test, schedule_choice_bench_add_post(&missed));
    CHECK(test, fold_planned(&missed));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    CHECK(test, schedule_mark_missed(schedule_choice_bench_schedule(), &item));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static void t_more_posts_than_slots_is_refused(ctest_t *test) {
    schedule_choice_bench_post post = planned(9u, 11u);
    posting_when_answer answer;
    open_with_limit(test, 1000u);
    for (uint32_t serial = 0; serial < 256u; serial++) {
        post.serial = serial;
        CHECK(test, schedule_choice_bench_add_post(&post));
    }
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    post.serial = 256u;
    CHECK(test, schedule_choice_bench_add_post(&post));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, WHEN_FULL_TIME);
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_TOO_MANY);
}

CTEST_SUITE("schedule_choice_full",
            {"one_below_the_limit_is_free", t_one_below_the_limit_is_free},
            {"exactly_at_the_limit_is_full", t_exactly_at_the_limit_is_full},
            {"now_on_a_full_day_is_refused", t_now_on_a_full_day_is_refused},
            {"own_time_other_channel_and_draft_do_not_count", t_own_time_other_channel_and_draft_do_not_count},
            {"sent_posts_count_once_and_failed_ones_do_not", t_sent_posts_count_once_and_failed_ones_do_not},
            {"planned_post_whose_sending_failed_does_not_count", t_planned_post_whose_sending_failed_does_not_count},
            {"missed_post_does_not_count", t_missed_post_does_not_count},
            {"more_posts_than_slots_is_refused", t_more_posts_than_slots_is_refused})
