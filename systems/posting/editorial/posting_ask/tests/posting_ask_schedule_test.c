#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_SCHED_EVENT_S = 216000, ASK_SCHED_RHYTHM_S = 115200 };

static posting_ask_bench ask_sched_bench;
static char ask_sched_args[256];
static char ask_sched_words[4097];
static const char *const ASK_SCHED_ID = "10000000000000000000000000000001";

static void ask_sched_setup(ctest_t *test, int64_t start_s) {
    static const rules_zone_set ZONE = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    static const rules_cadence_set RHYTHM = {.lead_s = 86400, .max_per_day = 1, .channel = 1, .pref_hour = 18};
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + start_s,
                                        .text = "Sched body"};
    CHECK(test, posting_ask_bench_open(&ask_sched_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_sched_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_sched_bench, 5, 1), EVTEST_OK);
    CHECK_EQ_U64(test, rules_apply_zone(posting_ask_bench_rules(), &ZONE), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &RHYTHM), RULES_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
}

static editorial_posting_answered ask_sched_call(ctest_t *test, const char *more) {
    posting_ask_bench_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = ask_sched_args};
    editorial_posting_answered answer = {0};
    (void)snprintf(ask_sched_args, sizeof ask_sched_args, "{\"post_id\":\"%s\"%s}", ASK_SCHED_ID, more);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_sched_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_sched_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_sched_bench, ask_sched_words, sizeof ask_sched_words));
    return answer;
}

static void ask_sched_expect_due(ctest_t *test, const char *more, int64_t due_s) {
    editorial_posting_answered answer = ask_sched_call(test, more);
    int64_t due_utc = 0;
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_I64(test, answer.period_from_utc, POSTING_ASK_BENCH_START_UTC + due_s);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_sched_bench, EDITORIAL_SCHEDULE_WANTED), 1);
    CHECK(test, posting_ask_bench_due(&ask_sched_bench, &due_utc));
    CHECK_EQ_I64(test, due_utc, POSTING_ASK_BENCH_START_UTC + due_s);
}

static void ask_sched_expect_refused(ctest_t *test, const char *more, uint8_t reason, const char *start) {
    editorial_posting_answered answer = ask_sched_call(test, more);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.reason, reason);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_sched_bench, EDITORIAL_SCHEDULE_WANTED), 0);
    CHECK(test, strncmp(ask_sched_words, start, strlen(start)) == 0);
}

static void t_ask_sched_each_form_plans_its_time(ctest_t *test) {
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_due(test, "", ASK_SCHED_RHYTHM_S);
    CHECK_EQ_STR(test, ask_sched_words,
                 "This post goes out on channel 1: Saturday, 16 January 2027 at 18:00 venue time (due_utc 1800115200). The"
                 " channel's rhythm gives this time. To change it, call schedule with at \"YYYY-MM-DD HH:MM\"; to stop it,"
                 " call withdraw.");
    ask_sched_expect_due(test, ",\"at\":\"2027-01-16 20:30\"", ASK_SCHED_RHYTHM_S + 9000);
    ask_sched_expect_due(test, ",\"at\":\"now\"", 0);
}

static void t_ask_sched_utc_form_plans_any_second(ctest_t *test) {
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_due(test, ",\"due_utc\":1799999000", -1000);
    CHECK(test, strstr(ask_sched_words, "That time is already over") != NULL);
    ask_sched_expect_due(test, ",\"due_utc\":1800216000", ASK_SCHED_EVENT_S);
    posting_ask_bench_rules()->zone_set = 0u;
    ask_sched_expect_due(test, ",\"due_utc\":1800216000", ASK_SCHED_EVENT_S);
    CHECK_EQ_STR(test, ask_sched_words, "");
}

static void t_ask_sched_utc_form_is_refused_after_the_start(ctest_t *test) {
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_refused(test, ",\"due_utc\":1800216001", POSTING_REASON_TIME_REFUSED,
                             "Not planned: what this post is about starts before that, on Sunday, 17 January 2027 at 22:00."
                             " The nearest time that works is Sunday, 17 January 2027 at 18:00: call schedule with at"
                             " \"2027-01-17 18:00\".");
    posting_ask_bench_rules()->zone_set = 0u;
    ask_sched_expect_refused(test, ",\"due_utc\":1800216001", POSTING_REASON_TIME_REFUSED,
                             "Not planned: what this post is about starts before that, on due_utc 1800216000.");
    CHECK(test, strstr(ask_sched_words, "No other time") == NULL);
}

static void t_ask_sched_utc_form_is_refused_once_the_event_has_begun(ctest_t *test) {
    ask_sched_setup(test, -60);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_refused(test, ",\"due_utc\":1800000600", POSTING_REASON_TIME_REFUSED,
                             "Not planned: what this post is about already started on Friday, 15 January 2027 at 09:59."
                             " No other time before the start works.");
    ask_sched_expect_refused(test, ",\"due_utc\":1799999900", POSTING_REASON_TIME_REFUSED,
                             "Not planned: what this post is about already started on ");
}

static void t_ask_sched_a_time_over_the_limit_is_refused(ctest_t *test) {
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_due(test, ",\"due_utc\":1799978400", -21600);
    ask_sched_expect_refused(test, ",\"due_utc\":1799978399", POSTING_REASON_TIME_REFUSED,
                             "Not planned: Friday, 15 January 2027 at 03:59 passed more than 6 h ago, and a post that late"
                             " is not sent. Call schedule with at \"now\" or with a later time.");
    posting_ask_bench_rules()->zone_set = 0u;
    ask_sched_expect_refused(test, ",\"due_utc\":1799978399", POSTING_REASON_TIME_REFUSED,
                             "Not planned: that time passed more than 6 h ago, and");
}

static void t_ask_sched_two_times_are_refused(ctest_t *test) {
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_refused(test, ",\"at\":\"now\",\"due_utc\":1801000000", POSTING_REASON_BAD_ARGS,
                             "Refused: give at or due_utc, not both.");
    ask_sched_expect_refused(test, ",\"at\":\"later\"", POSTING_REASON_TIME_REFUSED, "Refused: at must be a real date");
}

static void t_ask_sched_unapproved_post_is_never_planned(ctest_t *test) {
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    ask_sched_expect_refused(test, ",\"at\":\"now\"", POSTING_REASON_BAD_TRANSITION,
                             "Not planned: this post is not approved yet.");
    CHECK(test, posting_ask_bench_mark_approved(0u));
    entry->approved_hash[0] ^= 1u;
    ask_sched_expect_refused(test, ",\"at\":\"now\"", POSTING_REASON_BAD_RULE,
                             "Not planned: the text or the pictures are not the ones that were approved.");
}

static void t_ask_sched_closed_posts_say_why(ctest_t *test) {
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    entry->state = EDITORIAL_POST_STALE_STATE;
    ask_sched_expect_refused(test, "", POSTING_REASON_BAD_TRANSITION, "Not planned: the event or the channel changed");
    entry->state = EDITORIAL_POST_REJECTED_STATE;
    ask_sched_expect_refused(test, "", POSTING_REASON_BAD_TRANSITION, "Not planned: this post was rejected.");
    entry->state = EDITORIAL_POST_WITHDRAWN_STATE;
    entry->reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED;
    ask_sched_expect_refused(test, "", POSTING_REASON_BAD_TRANSITION, "Not planned: the event was cancelled");
    entry->reason = EDITORIAL_WITHDRAW_EVENT_REMOVED;
    ask_sched_expect_refused(test, "", POSTING_REASON_BAD_TRANSITION, "Not planned: the event is no longer in");
    entry->reason = 0u;
    ask_sched_expect_refused(test, "", POSTING_REASON_BAD_TRANSITION, "Not planned: this post was withdrawn. To use");
}

static void t_ask_sched_sent_post_stays_and_a_missed_one_goes_again(ctest_t *test) {
    schedule_entry *plan = &posting_ask_bench_schedule()->entries[0];
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    plan->due_utc = POSTING_ASK_BENCH_START_UTC - 7200;
    plan->state = EDITORIAL_POST_SCHEDULED_STATE;
    plan->channel = 1u;
    plan->fired = 1u;
    ask_sched_expect_refused(test, ",\"at\":\"now\"", POSTING_REASON_BAD_TRANSITION,
                             "Nothing changed: this post was already handed over for sending on Friday, 15 January 2027 at"
                             " 08:00.");
    plan->fired = 0u;
    plan->missed = 1u;
    ask_sched_expect_due(test, ",\"at\":\"now\"", 0);
    plan->fired = 1u;
    ask_sched_expect_due(test, ",\"at\":\"now\"", 0);
}

static void t_ask_sched_late_approval_waits_for_a_person(ctest_t *test) {
    ask_sched_setup(test, 39600);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    posting_ask_bench_rules()->channels[0].pref_hour = 9u;
    ask_sched_expect_refused(test, "", POSTING_REASON_TIME_REFUSED,
                             "Not planned: the rhythm of channel 1 gives no free time before the start on Friday, 15 January"
                             " 2027 at 21:00.");
    CHECK(test, strstr(ask_sched_words, "To send it right away, call schedule with at \"now\".") != NULL);
    ask_sched_expect_due(test, ",\"at\":\"now\"", 0);
}

static void t_ask_sched_approving_plans_nothing(ctest_t *test) {
    posting_ask_bench_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = ask_sched_args};
    editorial_posting_answered answer;
    uint8_t raw[EDITORIAL_HASH_BYTES] = {0};
    char hash[65];
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK(test, posting_ask_bench_approval_hash(0u, raw));
    posting_ask_bench_hex(raw, 32, hash);
    (void)snprintf(ask_sched_args, sizeof ask_sched_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", ASK_SCHED_ID,
                   hash);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_sched_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_sched_bench, &answer));
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_sched_bench, EDITORIAL_SCHEDULE_WANTED), 0);
}

static void t_ask_sched_held_post_waits_without_a_time(ctest_t *test) {
    posting_ask_bench_post_spec other = {.num = 2u, .channel = 1u, .text = "Other body",
                                         .start_utc = POSTING_ASK_BENCH_START_UTC + ASK_SCHED_EVENT_S};
    editorial_posting_answered answer;
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_ask_bench_rules(), 1u, 1u), RULES_OK);
    CHECK(test, posting_ask_bench_seed_post(&other, NULL));
    CHECK(test, posting_ask_bench_mark_approved(0u));
    for (uint32_t round = 0u; round < 2u; round++) {
        answer = ask_sched_call(test, "");
        CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
        CHECK_EQ_I64(test, answer.period_from_utc, 0);
        CHECK_EQ_I64(test, answer.period_to_utc, POSTING_ASK_BENCH_START_UTC + ASK_SCHED_EVENT_S - 86400);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_sched_bench, EDITORIAL_SCHEDULE_WANTED), 0);
    }
    ask_sched_expect_due(test, ",\"at\":\"now\"", 0);
    CHECK(test, posting_ask_bench_mark_approved(1u));
    ask_sched_expect_due(test, "", ASK_SCHED_RHYTHM_S);
}

static void t_ask_sched_a_day_given_by_hand_is_not_called_quiet(ctest_t *test) {
    static const uint8_t no_event[EDITORIAL_ID_BYTES] = {'N', 'O', 'E', 'V', 'N', 'T', 0, 0};
    ask_sched_setup(test, ASK_SCHED_EVENT_S);
    memcpy(posting_ask_bench_posts()->entries[0].event_id, no_event, EDITORIAL_ID_BYTES);
    memcpy(posting_ask_bench_content()->posts[0].event_id, no_event, EDITORIAL_ID_BYTES);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    ask_sched_expect_due(test, ",\"due_utc\":1800216000", ASK_SCHED_EVENT_S);
    CHECK(test, strstr(ask_sched_words, "is a quiet day") == NULL);
    {
        const rules_cadence_set rhythm = {.lead_s = 86400, .max_per_day = 1, .channel = 1, .pref_hour = 18, .quiet_weekdays = 127u};
        CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &rhythm), RULES_OK);
    }
    ask_sched_expect_due(test, ",\"due_utc\":1800216000", ASK_SCHED_EVENT_S);
    CHECK(test, strstr(ask_sched_words, "is a quiet day") == NULL);
    CHECK(test, strstr(ask_sched_words, "call schedule with at") != NULL);
}

CTEST_SUITE("posting_ask_schedule",
            {"held_post_waits_without_a_time", t_ask_sched_held_post_waits_without_a_time},
            {"each_form_plans_its_time", t_ask_sched_each_form_plans_its_time},
            {"utc_form_plans_any_second", t_ask_sched_utc_form_plans_any_second},
            {"utc_form_is_refused_after_the_start", t_ask_sched_utc_form_is_refused_after_the_start},
            {"utc_form_is_refused_once_the_event_has_begun", t_ask_sched_utc_form_is_refused_once_the_event_has_begun},
            {"a_time_over_the_limit_is_refused", t_ask_sched_a_time_over_the_limit_is_refused},
            {"two_times_are_refused", t_ask_sched_two_times_are_refused},
            {"unapproved_post_is_never_planned", t_ask_sched_unapproved_post_is_never_planned},
            {"closed_posts_say_why", t_ask_sched_closed_posts_say_why},
            {"sent_post_stays_and_a_missed_one_goes_again", t_ask_sched_sent_post_stays_and_a_missed_one_goes_again},
            {"late_approval_waits_for_a_person", t_ask_sched_late_approval_waits_for_a_person},
            {"approving_plans_nothing", t_ask_sched_approving_plans_nothing},
            {"a_day_given_by_hand_is_not_called_quiet", t_ask_sched_a_day_given_by_hand_is_not_called_quiet})
