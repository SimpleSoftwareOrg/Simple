#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static void late_open(ctest_t *test, uint32_t min_gap_s) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(1, min_gap_s));
    CHECK(test, bench_set_switch(1, 1));
}

static void late_at(int64_t age_s) {
    bench_set_time_s((int64_t)BENCH_BASE_TIME_S + age_s - 1);
}

static void late_answer(ctest_t *test, uint16_t operation, uint8_t outcome, uint16_t status) {
    outcall_want want = {0};
    channels_done_arg arg = {.flags = status != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : 0};
    outcall_done done;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, operation);
    done = bench_make_done(want.call, 1, operation, outcome);
    done.http_status = status;
    if (outcome == OUTCALL_OUTCOME_REFUSED && status == 0) arg.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void late_send(ctest_t *test, uint32_t num) {
    CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK, 200);
}

static void late_follow(ctest_t *test, uint32_t num, uint8_t operation) {
    editorial_pub_follow_op event = {.revision = 2, .operation = operation, .channel = 1, .remote_id_bytes = 2};
    unsigned char room[sizeof event + 2];
    bench_make_id(event.pub_id, num);
    bench_make_id(event.old_pub_id, num);
    bench_make_id(event.post_id, num);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "42", 2);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
}

static void t_late_exactly_at_the_limit_is_sent(ctest_t *test) {
    late_open(test, 0);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    late_at(21600);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
}

static void t_late_one_second_over_is_refused_with_words(ctest_t *test) {
    static const char words[] =
        "not sent: its time passed too long ago; to send it, schedule it again";
    channels_refusal_text refusal;
    channels_ended ended;
    char text[128];
    bench_tail_buf buf = {.fixed = &refusal, .fixed_len = sizeof refusal, .tail = text, .tail_cap = sizeof text};
    late_open(test, 0);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    late_at(21601);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, ended.http_status, 0);
    CHECK_EQ_U64(test, ended.call, 0);
    CHECK(test, bench_find_output_tail(CHANNELS_REFUSAL_TEXT, 0, &buf));
    CHECK_EQ_MEM(test, text, refusal.text_bytes, words, sizeof words - 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
    CHECK(test, chan_sync_bench_refold());
}

static void t_late_uses_the_limit_a_person_set(ctest_t *test) {
    late_open(test, 0);
    CHECK(test, bench_set_missed_limit(60));
    CHECK(test, bench_set_missed_limit(59));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    late_at(61);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK_EQ_U64(test, chan_sync_bench_book()->missed_limit_s, 60);
}

static void t_late_is_judged_only_when_the_channel_may_send(ctest_t *test) {
    late_open(test, 0);
    CHECK(test, bench_set_switch(1, 0));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    late_at(90000);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
}

static void t_late_one_refusal_a_tick_until_all_are_told(ctest_t *test) {
    late_open(test, 0);
    CHECK(test, bench_add_channel(2, 2, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(2, 1));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(2, 2, EDITORIAL_MODE_API));
    late_at(21601);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 0);
}

static void t_late_edit_and_delete_have_no_limit(ctest_t *test) {
    late_open(test, 0);
    late_follow(test, 1, EDITORIAL_FOLLOW_OP_DELETE);
    late_at(400000000);
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_DELETE, OUTCALL_OUTCOME_OK, 200);
    late_follow(test, 2, EDITORIAL_FOLLOW_OP_EDIT);
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_EDIT, OUTCALL_OUTCOME_OK, 200);
}

static void t_late_gap_holds_the_second_post(ctest_t *test) {
    clockwake_need need;
    late_open(test, 600);
    late_at(1);
    late_send(test, 1);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    need = chan_sync_need(chan_sync_bench_book(), (int64_t)(BENCH_BASE_TIME_S + 1) * 1000000);
    CHECK_EQ_U64(test, need.seconds, 600);
    CHECK_EQ_U64(test, chan_sync_gap_left(&chan_sync_bench_book()->channels[0], BENCH_BASE_TIME_S + 600), 1);
    CHECK_EQ_U64(test, chan_sync_gap_left(&chan_sync_bench_book()->channels[0], BENCH_BASE_TIME_S + 601), 0);
    CHECK(test, bench_tick(597));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(1));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_late_gap_outlives_a_stop_and_a_restart(ctest_t *test) {
    late_open(test, 600);
    late_at(1);
    late_send(test, 1);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_set_switch(1, 0));
    CHECK(test, chan_sync_bench_refold());
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_tick(300));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(298));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_late_gap_does_not_hold_edit_or_delete(ctest_t *test) {
    late_open(test, 600);
    late_send(test, 1);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    late_follow(test, 1, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_DELETE, OUTCALL_OUTCOME_OK, 200);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_late_gap_counts_a_post_that_may_be_out(ctest_t *test) {
    late_open(test, 600);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_SEND, OUTCALL_OUTCOME_LOST, 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(599));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_late_gap_ignores_a_refused_post(ctest_t *test) {
    late_open(test, 600);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    late_answer(test, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED, 400);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_late_gap_survives_a_clock_set_back(ctest_t *test) {
    late_open(test, 600);
    late_at(100000);
    CHECK(test, bench_set_missed_limit(604800));
    late_send(test, 1);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    late_at(99990);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    late_at(1000);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void late_failures(ctest_t *test, uint32_t first, uint32_t count, bool ours) {
    for (uint32_t num = first; num < first + count; num++) {
        CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
        CHECK(test, bench_tick(0));
        if (ours) late_answer(test, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED, 0);
        else late_answer(test, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED, 400);
    }
}

static void t_late_our_own_refusals_never_stop_the_channel(ctest_t *test) {
    late_open(test, 0);
    late_failures(test, 1, 5, true);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].halted, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].fail_streak, 0);
}

static void t_late_our_own_refusal_does_not_reset_the_count(ctest_t *test) {
    late_open(test, 0);
    late_failures(test, 1, 4, false);
    late_failures(test, 5, 1, true);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].halted, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].fail_streak, 4);
    late_failures(test, 6, 1, false);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].halted, 1);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].halt_reason, CHANNELS_ALERT_REPEATED_FAILURE);
}

static void t_late_refusals_never_stop_the_channel(ctest_t *test) {
    late_open(test, 0);
    for (uint32_t num = 1; num <= 6; num++) CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    late_at(21601);
    for (uint32_t num = 1; num <= 6; num++) CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].halted, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].fail_streak, 0);
}

CTEST_SUITE("chan_sync_late",
            {"exactly_at_the_limit_is_sent", t_late_exactly_at_the_limit_is_sent},
            {"one_second_over_is_refused_with_words", t_late_one_second_over_is_refused_with_words},
            {"uses_the_limit_a_person_set", t_late_uses_the_limit_a_person_set},
            {"is_judged_only_when_the_channel_may_send", t_late_is_judged_only_when_the_channel_may_send},
            {"one_refusal_a_tick_until_all_are_told", t_late_one_refusal_a_tick_until_all_are_told},
            {"edit_and_delete_have_no_limit", t_late_edit_and_delete_have_no_limit},
            {"gap_holds_the_second_post", t_late_gap_holds_the_second_post},
            {"gap_outlives_a_stop_and_a_restart", t_late_gap_outlives_a_stop_and_a_restart},
            {"gap_does_not_hold_edit_or_delete", t_late_gap_does_not_hold_edit_or_delete},
            {"gap_counts_a_post_that_may_be_out", t_late_gap_counts_a_post_that_may_be_out},
            {"gap_ignores_a_refused_post", t_late_gap_ignores_a_refused_post},
            {"gap_survives_a_clock_set_back", t_late_gap_survives_a_clock_set_back},
            {"our_own_refusals_never_stop_the_channel", t_late_our_own_refusals_never_stop_the_channel},
            {"our_own_refusal_does_not_reset_the_count", t_late_our_own_refusal_does_not_reset_the_count},
            {"refusals_never_stop_the_channel", t_late_refusals_never_stop_the_channel})
