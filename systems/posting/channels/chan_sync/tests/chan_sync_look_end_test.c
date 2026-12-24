#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum {
    END_PUB = 7,
    END_LOOKS_MOST = 9
};

static void end_open(ctest_t *test, uint32_t limit_s, int64_t event_start_s) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    channels_done_arg sent = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_want want;
    outcall_done done;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(2, 2, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(2, 1));
    CHECK(test, bench_set_missed_limit(limit_s));
    bench_make_id(pub_id, END_PUB);
    if (event_start_s != 0) bench_event_starts(pub_id, (int64_t)BENCH_BASE_TIME_S + event_start_s);
    CHECK(test, bench_queue_pub(END_PUB, 2, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 2, CHANNELS_OP_SEND, OUTCALL_OUTCOME_LOST);
    done = bench_done_with_arg(&done, &sent);
    CHECK(test, bench_answer(&done));
}

static bool end_look(ctest_t *test, uint8_t outcome, uint32_t retry_after_s) {
    static const uint32_t waits[5] = {60, 120, 240, 480, 900};
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_ABSENT};
    outcall_want want;
    outcall_done done;
    uint32_t looks = bench_book()->items[0].checks_done;
    CHECK(test, looks < 5u);
    CHECK(test, bench_tick(0) && bench_tick(waits[looks < 5u ? looks : 0u] - 1u));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 2, CHANNELS_OP_CHECK, outcome);
    done.retry_after_s = retry_after_s;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    return bench_count_kind(CHANNELS_ALERT) == 0;
}

static uint32_t end_looks(ctest_t *test) {
    uint32_t looks = 1;
    channels_alert alert;
    while (looks < END_LOOKS_MOST && end_look(test, OUTCALL_OUTCOME_OK, 0)) looks++;
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK_EQ_U64(test, alert.failure_count, looks);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 2).total, 0);
    return looks;
}

static void t_look_end_comes_at_once_when_two_posts_fit(ctest_t *test) {
    static const uint8_t FLAGS[] = {CHANNELS_DONE_FLAG_TWO_FIT, CHANNELS_DONE_FLAG_LIST_GOES_ON};
    static const char DOUBTS[] = {CHANNELS_DOUBT_TWO_FIT, CHANNELS_DOUBT_LIST_GOES_ON};
    for (size_t index = 0; index < sizeof FLAGS; index++) {
        channels_done_arg arg = {.flags = FLAGS[index] | CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_UNSURE};
        unsigned char result[sizeof(channels_check_result) + 1u];
        outcall_want want;
        outcall_done done;
        channels_alert alert;
        end_open(test, 21600, 0);
        CHECK(test, bench_tick(0) && bench_tick(59));
        CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
        done = bench_make_done(want.call, 2, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
        done = bench_done_with_arg(&done, &arg);
        CHECK(test, bench_answer(&done));
        CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
        CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
        CHECK_EQ_U64(test, alert.failure_count, 1);
        CHECK(test, bench_find_output(CHANNELS_CHECK_RESULT, 0, result, sizeof result));
        CHECK_EQ_U64(test, result[sizeof(channels_check_result)], (unsigned char)DOUBTS[index]);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CHECK_WANTED), 0);
        CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 2).total, 0);
    }
}

static void t_look_end_five_looks_when_there_is_time(ctest_t *test) {
    end_open(test, 21600, 0);
    CHECK_EQ_U64(test, end_looks(test), 5);
    end_open(test, 21600, 21600);
    CHECK_EQ_U64(test, end_looks(test), 5);
}

static void t_look_end_comes_early_before_the_event(ctest_t *test) {
    end_open(test, 21600, 1500);
    CHECK_EQ_U64(test, end_looks(test), 3);
    end_open(test, 21600, 300);
    CHECK_EQ_U64(test, end_looks(test), 1);
}

static void t_look_end_comes_early_before_the_missed_limit(ctest_t *test) {
    end_open(test, 1500, 0);
    CHECK_EQ_U64(test, end_looks(test), 3);
    end_open(test, 1500, 21600);
    CHECK_EQ_U64(test, end_looks(test), 3);
}

static void t_look_end_too_late_anyway_looks_to_the_end(ctest_t *test) {
    end_open(test, 21600, -60);
    CHECK_EQ_U64(test, end_looks(test), 5);
}

static void t_look_end_a_long_wait_past_the_time_tells_at_once(ctest_t *test) {
    end_open(test, 21600, 3600);
    CHECK(test, !end_look(test, OUTCALL_OUTCOME_LIMITED, 3600));
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 2).total, 0);
    end_open(test, 21600, 7200);
    CHECK(test, end_look(test, OUTCALL_OUTCOME_LIMITED, 3600));
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 2).total, 1);
}

static void t_look_end_a_rejected_post_is_refused_and_not_sent_again(ctest_t *test) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_REJECTED_AFTER};
    channels_ended ended;
    outcall_want want;
    outcall_done done;
    end_open(test, 21600, 0);
    CHECK(test, bench_tick(0) && bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 2, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, ended.retryable, 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 2).total, 0);
    CHECK(test, bench_tick(3600));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_look_end_leaves_a_person_fifteen_minutes(ctest_t *test) {
    CHECK(test, chan_sync_look_fits(10960, 10000, 60));
    CHECK(test, !chan_sync_look_fits(10959, 10000, 60));
    CHECK(test, !chan_sync_look_fits(10001, 10000, 60));
    CHECK(test, chan_sync_look_fits(10000, 10000, 60));
    CHECK(test, chan_sync_look_fits(INT64_MAX, 10000, UINT32_MAX));
}

CTEST_SUITE("chan_sync_look_end",
            {"comes_at_once_when_two_posts_fit", t_look_end_comes_at_once_when_two_posts_fit},
            {"five_looks_when_there_is_time", t_look_end_five_looks_when_there_is_time},
            {"comes_early_before_the_event", t_look_end_comes_early_before_the_event},
            {"comes_early_before_the_missed_limit", t_look_end_comes_early_before_the_missed_limit},
            {"too_late_anyway_looks_to_the_end", t_look_end_too_late_anyway_looks_to_the_end},
            {"a_long_wait_past_the_time_tells_at_once", t_look_end_a_long_wait_past_the_time_tells_at_once},
            {"a_rejected_post_is_refused_and_not_sent_again", t_look_end_a_rejected_post_is_refused_and_not_sent_again},
            {"leaves_a_person_fifteen_minutes", t_look_end_leaves_a_person_fifteen_minutes})
