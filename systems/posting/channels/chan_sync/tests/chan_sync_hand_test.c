#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { HAND_POST = 1002 };

static void hand_mode(ctest_t *test, uint8_t mode) {
    const editorial_channel_set event = {.channel = 1, .mode = mode, .enabled = 1, .lang_count = 1};
    CHECK(test, chan_sync_bench_step(BENCH_CHANNEL_SET_KIND, &event, sizeof event));
}

static void hand_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(1, 0));
    CHECK(test, bench_set_switch(1, 1));
}

static void hand_follow(ctest_t *test, uint32_t num, uint8_t operation) {
    editorial_pub_follow_op event = {.revision = 2, .operation = operation, .channel = 1, .remote_id_bytes = 2};
    unsigned char room[sizeof event + 2];
    bench_make_id(event.pub_id, num);
    bench_make_id(event.old_pub_id, num);
    bench_make_id(event.post_id, num);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "42", 2);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
}

static void hand_told(ctest_t *test, const char *words, uint8_t outcome) {
    channels_refusal_text refusal;
    channels_ended ended;
    char text[128];
    bench_tail_buf buf = {.fixed = &refusal, .fixed_len = sizeof refusal, .tail = text, .tail_cap = sizeof text};
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, ended.call, 0);
    CHECK_EQ_U64(test, ended.outcall_outcome, outcome);
    CHECK(test, bench_find_output_tail(CHANNELS_REFUSAL_TEXT, 0, &buf));
    CHECK_EQ_MEM(test, text, refusal.text_bytes, words, strlen(words));
}

static outcall_done hand_done(ctest_t *test, uint8_t outcome, uint8_t flags) {
    const channels_done_arg arg = {.flags = flags};
    outcall_want want = {0};
    outcall_done done;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 1, want.operation, outcome);
    if (outcome == OUTCALL_OUTCOME_OK) done.http_status = 200;
    return bench_done_with_arg(&done, &arg);
}

static void hand_nothing_left(ctest_t *test) {
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    hand_mode(test, EDITORIAL_MODE_API);
    CHECK(test, bench_tick(3600));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_sync_bench_refold());
}

static void t_hand_a_waiting_post_is_told_and_leaves_the_queue(ctest_t *test) {
    static const uint8_t modes[] = {EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    for (size_t index = 0; index < sizeof modes; index++) {
        hand_open(test);
        CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
        hand_mode(test, modes[index]);
        CHECK_EQ_U64(test, chan_sync_need(chan_sync_bench_book(), (int64_t)BENCH_BASE_TIME_S * 1000000).seconds, 1);
        CHECK(test, bench_tick(0));
        hand_told(test, "not sent: this channel was set to be worked by hand", OUTCALL_OUTCOME_OK);
        hand_nothing_left(test);
    }
}

static void t_hand_a_waiting_change_is_told_as_refused(ctest_t *test) {
    static const uint8_t operations[] = {EDITORIAL_FOLLOW_OP_EDIT, EDITORIAL_FOLLOW_OP_DELETE};
    for (size_t index = 0; index < sizeof operations; index++) {
        hand_open(test);
        hand_follow(test, 1, operations[index]);
        hand_mode(test, EDITORIAL_MODE_MANUAL);
        CHECK(test, bench_tick(0));
        hand_told(test, "not done: this channel was set to be worked by hand", OUTCALL_OUTCOME_REFUSED);
        hand_nothing_left(test);
    }
}

static void t_hand_a_switched_off_channel_is_told_as_well(ctest_t *test) {
    hand_open(test);
    CHECK(test, bench_set_switch(1, 0));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, bench_tick(0));
    hand_told(test, "not sent: this channel was set to be worked by hand", OUTCALL_OUTCOME_OK);
}

static void t_hand_a_call_on_its_way_is_let_finish(ctest_t *test) {
    outcall_done done;
    channels_ended ended;
    hand_open(test);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    done = hand_done(test, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED);
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_LIVE);
}

static void hand_descriptor(ctest_t *test) {
    const editorial_channel_desc desc = {.channel = 1, .mode = EDITORIAL_MODE_MANUAL, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .enabled = 1};
    CHECK(test, chan_sync_bench_step(BENCH_CHANNEL_DESC_KIND, &desc, sizeof desc));
}

static void t_hand_the_answer_of_a_call_is_noted_without_a_service(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_OK, OUTCALL_OUTCOME_LOST};
    for (size_t index = 0; index < sizeof outcomes; index++) {
        outcall_done done;
        channels_ended ended;
        hand_open(test);
        CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
        CHECK(test, bench_tick(0));
        done = hand_done(test, outcomes[index], CHANNELS_DONE_FLAG_EXCHANGED);
        hand_mode(test, EDITORIAL_MODE_MANUAL);
        hand_descriptor(test);
        CHECK(test, bench_answer(&done));
        CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
        CHECK_EQ_U64(test, ended.result, index == 0 ? CHANNELS_RESULT_LIVE : CHANNELS_RESULT_UNKNOWN);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), index);
        hand_nothing_left(test);
    }
}

static void t_hand_a_call_stopped_at_the_last_moment_is_told(ctest_t *test) {
    outcall_done done;
    hand_open(test);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    done = hand_done(test, OUTCALL_OUTCOME_REFUSED, CHANNELS_DONE_FLAG_NOT_SENT);
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    CHECK(test, bench_tick(0));
    hand_told(test, "not sent: this channel was set to be worked by hand", OUTCALL_OUTCOME_OK);
    hand_nothing_left(test);
}

static void hand_stopped_by_the_last_look(ctest_t *test, outcall_done *done) {
    hand_open(test);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    *done = hand_done(test, OUTCALL_OUTCOME_REFUSED, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void hand_answered(ctest_t *test, const outcall_done *done) {
    channels_ended ended = {0};
    CHECK(test, bench_answer(done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
}

static void t_hand_a_call_held_for_a_quiet_day_is_told(ctest_t *test) {
    outcall_done done;
    hand_stopped_by_the_last_look(test, &done);
    posting_last_look_date_quiet(bench_last_look(), (int32_t)((int64_t)BENCH_BASE_TIME_S / 86400), UINT64_MAX);
    hand_answered(test, &done);
    CHECK(test, bench_tick(0) && bench_tick(5));
    hand_told(test, "not sent: its day was made a quiet day while it waited to leave", OUTCALL_OUTCOME_OK);
    hand_nothing_left(test);
}

static void t_hand_a_call_held_for_the_switch_waits_for_it(ctest_t *test) {
    outcall_done done;
    hand_stopped_by_the_last_look(test, &done);
    posting_last_look_switch(bench_last_look(), 1, false);
    CHECK(test, bench_set_switch(1, 0));
    hand_answered(test, &done);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED) + bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    posting_last_look_switch(bench_last_look(), 1, true);
    CHECK(test, bench_set_switch(1, 1) && bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_hand_a_look_that_waits_is_given_to_a_person(ctest_t *test) {
    outcall_done done;
    channels_alert alert;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    done = hand_done(test, OUTCALL_OUTCOME_LOST, 0);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
    CHECK_EQ_U64(test, alert.stopped, 0);
    hand_nothing_left(test);
}

static void t_hand_one_a_tick_oldest_first(ctest_t *test) {
    channels_ended ended;
    uint8_t wanted[CHANNELS_ID_BYTES];
    hand_open(test);
    for (uint32_t num = 1; num <= 3; num++) CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    hand_mode(test, EDITORIAL_MODE_DESK);
    for (uint32_t num = 1; num <= 3; num++) {
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
        CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
        bench_make_id(wanted, num);
        CHECK_EQ_MEM(test, ended.pub_id, sizeof ended.pub_id, wanted, sizeof wanted);
    }
    hand_nothing_left(test);
}

static void t_hand_and_back_at_once_sends_nothing_old(ctest_t *test) {
    hand_open(test);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    hand_mode(test, EDITORIAL_MODE_API);
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    hand_told(test, "not sent: this channel was set to be worked by hand", OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_hand_is_not_offered_a_post_beside_an_older_message(ctest_t *test) {
    hand_open(test);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    bench_hold_message(1, HAND_POST, 1)->state = POSTING_BOOK_PUB_LIVE;
    hand_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, bench_tick(0));
    hand_told(test, "not sent: an older message of this post is online or could be", OUTCALL_OUTCOME_OK);
    hand_nothing_left(test);
}

static void t_hand_a_post_that_a_person_put_online_is_held(ctest_t *test) {
    hand_open(test);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    bench_hold_message(2, HAND_POST, 1)->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, bench_tick(0));
    hand_told(test, "not sent: this post is online already", OUTCALL_OUTCOME_OK);
    hand_nothing_left(test);
}

CTEST_SUITE("chan_sync_hand",
            {"a_call_held_for_a_quiet_day_is_told", t_hand_a_call_held_for_a_quiet_day_is_told},
            {"a_call_held_for_the_switch_waits_for_it", t_hand_a_call_held_for_the_switch_waits_for_it},
            {"a_post_that_a_person_put_online_is_held", t_hand_a_post_that_a_person_put_online_is_held},
            {"is_not_offered_a_post_beside_an_older_message", t_hand_is_not_offered_a_post_beside_an_older_message},
            {"and_back_at_once_sends_nothing_old", t_hand_and_back_at_once_sends_nothing_old},
            {"a_waiting_post_is_told_and_leaves_the_queue", t_hand_a_waiting_post_is_told_and_leaves_the_queue},
            {"a_waiting_change_is_told_as_refused", t_hand_a_waiting_change_is_told_as_refused},
            {"a_switched_off_channel_is_told_as_well", t_hand_a_switched_off_channel_is_told_as_well},
            {"the_answer_of_a_call_is_noted_without_a_service", t_hand_the_answer_of_a_call_is_noted_without_a_service},
            {"a_call_on_its_way_is_let_finish", t_hand_a_call_on_its_way_is_let_finish},
            {"a_call_stopped_at_the_last_moment_is_told", t_hand_a_call_stopped_at_the_last_moment_is_told},
            {"a_look_that_waits_is_given_to_a_person", t_hand_a_look_that_waits_is_given_to_a_person},
            {"one_a_tick_oldest_first", t_hand_one_a_tick_oldest_first})
