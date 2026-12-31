#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { ONE = 1, OTHER = 2, PLACE = 3, LOOK_S = 59, NET_S = 900, HOUR_S = 3600, LIMIT_S = 21600, POSTS = 3, GAP_S = 120, GROWTH = 9 };

static void key_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(ONE, 0));
    CHECK(test, bench_set_gap(OTHER, 0));
    CHECK(test, bench_set_switch(ONE, 1));
    CHECK(test, bench_set_switch(OTHER, 1));
}

static void key_wants(ctest_t *test, uint32_t missed, uint32_t wants) {
    CHECK(test, bench_tick_or_idle(missed));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), wants);
}

static outcall_want key_leaves(ctest_t *test, uint32_t missed, uint8_t channel) {
    outcall_want want = {0};
    key_wants(test, missed, 1);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK(test, bench_leaves(channel));
    return want;
}

static void key_answers(ctest_t *test, const outcall_want *want, uint8_t channel, uint8_t outcome) {
    const channels_done_arg arg = {.flags = outcome == OUTCALL_OUTCOME_OK ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done = bench_make_done(want->call, channel, want->operation, outcome);
    done.http_status = outcome == OUTCALL_OUTCOME_OK ? 200 : 0;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static uint8_t key_reason(uint8_t channel) { return (uint8_t)chan_sync_waiting(chan_sync_bench_book(), channel).reason; }

static void t_locked_before_the_time_sends_nothing_and_says_why(ctest_t *test) {
    key_open(test);
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    key_wants(test, 0, 0);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_KEY_LOCKED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 0);
    CHECK(test, bench_store_seen(CHANNELS_STORE_AWAY));
    key_wants(test, 0, 0);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_KEY_AWAY);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_READY);
    key_wants(test, 0, 1);
    CHECK(test, chan_sync_bench_refold());
}

static void t_a_locked_answer_is_no_failed_try(ctest_t *test) {
    channels_ended ended = {0};
    channels_started started = {0};
    chan_sync_failure failure;
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_LOCKED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, ended.outcall_outcome, OUTCALL_OUTCOME_KEY_LOCKED);
    CHECK_EQ_U64(test, ended.retryable, 1);
    CHECK(test, !chan_sync_last_failure(chan_sync_bench_book(), ONE, &failure));
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[ONE - 1].halted, 0);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_KEY_LOCKED);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    key_wants(test, 0, 1);
    CHECK(test, bench_find_output(CHANNELS_STARTED, 0, &started, sizeof started));
    CHECK_EQ_U64(test, started.attempt, 1);
    CHECK(test, chan_sync_bench_refold());
}

static void t_one_locked_answer_holds_every_channel(ctest_t *test) {
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_LOCKED);
    CHECK(test, bench_queue_pub(2, OTHER, EDITORIAL_MODE_API));
    key_wants(test, 0, 0);
    CHECK_EQ_U64(test, key_reason(OTHER), CHAN_WAIT_KEY_LOCKED);
}

static void t_a_store_away_holds_only_the_channel_that_asked(ctest_t *test) {
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_AWAY);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_KEY_AWAY);
    CHECK(test, bench_queue_pub(2, OTHER, EDITORIAL_MODE_API));
    (void)key_leaves(test, 0, OTHER);
}

static void t_a_lost_store_seen_costs_at_most_the_net(ctest_t *test) {
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_LOCKED);
    key_wants(test, NET_S - 2, 0);
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[ONE - 1].key_hold, CHAN_KEY_FREE);
    CHECK(test, chan_sync_bench_refold());
}

static void key_stays_locked(ctest_t *test, uint32_t nets) {
    outcall_want want;
    for (uint32_t net = 0; net < nets; net++) {
        want = key_leaves(test, NET_S - 1, ONE);
        key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_LOCKED);
    }
}

static void t_after_an_hour_they_go_in_order_and_at_the_usual_pace(ctest_t *test) {
    outcall_want want;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(ONE, GAP_S));
    CHECK(test, bench_set_switch(ONE, 1));
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    for (uint32_t post = 1; post <= POSTS; post++) CHECK(test, bench_queue_pub(post, ONE, EDITORIAL_MODE_API));
    key_stays_locked(test, HOUR_S / NET_S);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    for (uint32_t post = 1; post <= POSTS; post++) {
        uint8_t expected[CHANNELS_ID_BYTES];
        if (post > 1) key_wants(test, GAP_S - 2, 0);
        want = key_leaves(test, 0, ONE);
        bench_make_id(expected, post);
        CHECK_EQ_MEM(test, chan_sync_in_flight(chan_sync_bench_book(), ONE)->pub_id, CHANNELS_ID_BYTES, expected, CHANNELS_ID_BYTES);
        key_answers(test, &want, ONE, OUTCALL_OUTCOME_OK);
    }
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 0);
}

static void t_after_a_day_a_late_post_asks_a_person(ctest_t *test) {
    channels_ended ended = {0};
    key_open(test);
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    bench_set_time_s((int64_t)BENCH_BASE_TIME_S + 4 * LIMIT_S);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 1);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    key_wants(test, 0, 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_REFUSAL_TEXT), 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 0);
}

static void t_a_missing_key_stops_the_channel_as_before(ctest_t *test) {
    channels_alert alert = {0};
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_NOT_CONFIGURED);
    CHECK_EQ_U64(test, alert.channel, ONE);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_HALTED);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    key_wants(test, 0, 0);
}

static void t_away_although_open_waits_longer_each_time(ctest_t *test) {
    static const uint32_t waits[GROWTH] = {1, 10, 20, 40, 80, 160, 320, 640, NET_S};
    outcall_want want;
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, ONE);
    for (uint32_t round = 0; round < GROWTH; round++) {
        key_answers(test, &want, ONE, OUTCALL_OUTCOME_KEY_AWAY);
        CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
        if (waits[round] > 1) key_wants(test, waits[round] - 2, 0);
        want = key_leaves(test, 0, ONE);
    }
    key_answers(test, &want, ONE, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[ONE - 1].key_misses, 0);
    CHECK(test, chan_sync_bench_refold());
}

static void t_a_restart_keeps_the_wait(ctest_t *test) {
    key_open(test);
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    key_wants(test, 0, 0);
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, chan_sync_bench_refold());
    key_wants(test, 0, 0);
    CHECK_EQ_U64(test, key_reason(ONE), CHAN_WAIT_KEY_LOCKED);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    key_wants(test, 0, 1);
}

static void t_an_unknown_end_is_never_a_wait_for_the_key(ctest_t *test) {
    channels_ended ended = {0};
    key_open(test);
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    (void)key_leaves(test, 0, ONE);
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_UNKNOWN);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    key_wants(test, 0, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 0);
}

static void t_a_token_that_needs_the_locked_key_is_asked_again(ctest_t *test) {
    outcall_want want;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_tokenless_channel(PLACE, PLACE, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(PLACE, 1));
    CHECK(test, bench_queue_pub(1, PLACE, EDITORIAL_MODE_API));
    want = key_leaves(test, 0, PLACE);
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_TOKEN_REFRESH);
    key_answers(test, &want, PLACE, OUTCALL_OUTCOME_KEY_LOCKED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[PLACE - 1].halted, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[PLACE - 1].refresh_used, 0);
    key_wants(test, 0, 0);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    want = key_leaves(test, 0, PLACE);
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_TOKEN_REFRESH);
    CHECK(test, chan_sync_bench_refold());
}

static void t_a_look_that_needs_the_locked_key_uses_up_no_look(ctest_t *test) {
    outcall_want want;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(OTHER, OTHER, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(OTHER, 1));
    CHECK(test, bench_queue_pub(1, OTHER, EDITORIAL_MODE_API));
    (void)key_leaves(test, 0, OTHER);
    CHECK(test, chan_sync_bench_start(2));
    key_wants(test, 0, 0);
    want = key_leaves(test, LOOK_S, OTHER);
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    key_answers(test, &want, OTHER, OUTCALL_OUTCOME_KEY_LOCKED);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CHECK_RESULT), 0);
    CHECK_EQ_U64(test, key_reason(OTHER), CHAN_WAIT_KEY_LOCKED);
    CHECK(test, bench_store_seen(CHANNELS_STORE_OPEN));
    want = key_leaves(test, 0, OTHER);
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    CHECK(test, chan_sync_bench_refold());
}

CTEST_SUITE("chan_sync_key",
            {"a_token_that_needs_the_locked_key_is_asked_again", t_a_token_that_needs_the_locked_key_is_asked_again},
            {"a_look_that_needs_the_locked_key_uses_up_no_look", t_a_look_that_needs_the_locked_key_uses_up_no_look},
            {"locked_before_the_time_sends_nothing_and_says_why", t_locked_before_the_time_sends_nothing_and_says_why},
            {"a_locked_answer_is_no_failed_try", t_a_locked_answer_is_no_failed_try},
            {"one_locked_answer_holds_every_channel", t_one_locked_answer_holds_every_channel},
            {"a_store_away_holds_only_the_channel_that_asked", t_a_store_away_holds_only_the_channel_that_asked},
            {"a_lost_store_seen_costs_at_most_the_net", t_a_lost_store_seen_costs_at_most_the_net},
            {"after_an_hour_they_go_in_order_and_at_the_usual_pace", t_after_an_hour_they_go_in_order_and_at_the_usual_pace},
            {"after_a_day_a_late_post_asks_a_person", t_after_a_day_a_late_post_asks_a_person},
            {"a_missing_key_stops_the_channel_as_before", t_a_missing_key_stops_the_channel_as_before},
            {"away_although_open_waits_longer_each_time", t_away_although_open_waits_longer_each_time},
            {"a_restart_keeps_the_wait", t_a_restart_keeps_the_wait},
            {"an_unknown_end_is_never_a_wait_for_the_key", t_an_unknown_end_is_never_a_wait_for_the_key})
