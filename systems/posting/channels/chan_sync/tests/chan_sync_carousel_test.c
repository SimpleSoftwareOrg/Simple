#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { CAROUSEL_TEST_TOTAL = 3 };

static void carousel_answer_quota(ctest_t *test, const outcall_want *want, uint32_t used, uint32_t total) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .error_code = used, .expires_in_s = total};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0));
}

static void carousel_open_quota_done(ctest_t *test, outcall_want *send) {
    outcall_want quota;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(300u, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &quota, sizeof quota));
    CHECK_EQ_U64(test, quota.operation, CHANNELS_OP_CHECK);
    carousel_answer_quota(test, &quota, 0u, 100u);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, send, sizeof *send));
    CHECK_EQ_U64(test, send->operation, CHANNELS_OP_SEND);
}

static void check_ended_tail(ctest_t *test, const char *cid) {
    channels_ended ended;
    char tail[CHANNELS_REMOTE_ID_MAX + 1];
    bench_tail_buf buf = {.fixed = &ended, .fixed_len = sizeof ended, .tail = tail, .tail_cap = sizeof tail};
    CHECK(test, bench_find_output_tail(CHANNELS_ENDED, 0, &buf));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTAINER_READY);
    CHECK_EQ_U64(test, ended.remote_id_bytes, strlen(cid));
    CHECK_EQ_MEM(test, tail, strlen(cid), cid, strlen(cid));
}

static void check_carousel_ready(ctest_t *test, const char *cid, uint8_t slot, uint8_t total) {
    channels_carousel_item_ready ready;
    char tail[CHANNELS_CAROUSEL_ID_MAX + 1];
    bench_tail_buf buf = {.fixed = &ready, .fixed_len = sizeof ready, .tail = tail, .tail_cap = sizeof tail};
    CHECK(test, bench_find_output_tail(CHANNELS_CAROUSEL_ITEM_READY, 0, &buf));
    CHECK_EQ_U64(test, ready.channel, 5u);
    CHECK_EQ_U64(test, ready.slot, slot);
    CHECK_EQ_U64(test, ready.total, total);
    CHECK_EQ_U64(test, ready.container_id_bytes, strlen(cid));
    CHECK_EQ_MEM(test, tail, strlen(cid), cid, strlen(cid));
}

static void carousel_container_answer(ctest_t *test, const outcall_want *want, const char *cid) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = 1,
                             .remote_id_bytes = (uint8_t)strlen(cid)};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    memcpy(arg.remote_id, cid, strlen(cid));
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    check_ended_tail(test, cid);
}

static void carousel_item_answer(ctest_t *test, const outcall_want *want, const char *cid, uint8_t slot) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = CAROUSEL_TEST_TOTAL,
                             .remote_id_bytes = (uint8_t)strlen(cid)};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    memcpy(arg.remote_id, cid, strlen(cid));
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    check_ended_tail(test, cid);
    check_carousel_ready(test, cid, slot, CAROUSEL_TEST_TOTAL);
}

static void carousel_plain_container_answer(ctest_t *test, const outcall_want *want, const char *cid) {
    carousel_container_answer(test, want, cid);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CAROUSEL_ITEM_READY), 0);
}

static void carousel_next_want(ctest_t *test, outcall_want *want, uint16_t operation, const char *ref) {
    channels_call_arg arg;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, want, sizeof *want));
    CHECK_EQ_U64(test, want->operation, operation);
    memcpy(&arg, want->arg, sizeof arg);
    CHECK_EQ_U64(test, arg.ref_bytes, strlen(ref));
    CHECK_EQ_I64(test, memcmp(arg.ref, ref, strlen(ref)), 0);
}

static void carousel_answer_live(ctest_t *test, const outcall_want *want) {
    channels_done_arg live_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "media"};
    channels_ended live;
    char tail[16];
    bench_tail_buf tail_buf = {.fixed = &live, .fixed_len = sizeof live, .tail = tail, .tail_cap = sizeof tail};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_PUBLISH_STEP, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &live_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output_tail(CHANNELS_ENDED, 0, &tail_buf));
    CHECK_EQ_U64(test, live.result, CHANNELS_RESULT_LIVE);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 5u).total, 0);
}

static void t_chan_carousel_full_flow(ctest_t *test) {
    outcall_want want;
    carousel_open_quota_done(test, &want);
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "");
    carousel_item_answer(test, &want, "item1", 1u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "1");
    carousel_item_answer(test, &want, "item2", 2u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "2");
    carousel_item_answer(test, &want, "item3", 3u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "carousel");
    carousel_plain_container_answer(test, &want, "car");
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_PUBLISH_STEP, "car");
    carousel_answer_live(test, &want);
}

static void carousel_unknown_reply(ctest_t *test, const outcall_want *want) {
    channels_done_arg unknown_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5,
                                     .remote_id = "item2"};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_BAD_ANSWER);
    channels_check_wanted wanted;
    done.http_status = 200;
    done = bench_done_with_arg(&done, &unknown_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_CHECK_WANTED, 0, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.wait_s, 60);
    CHECK_EQ_U64(test, wanted.step, CHANNELS_STEP_CONTAINER);
}

static void t_chan_carousel_unknown_item_status_resolves(ctest_t *test) {
    outcall_want want;
    channels_ended ended;
    channels_done_arg present_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_PRESENT,
                                     .remote_id_bytes = 5, .remote_id = "item2", .expires_in_s = 3};
    outcall_done done;
    carousel_open_quota_done(test, &want);
    carousel_item_answer(test, &want, "item1", 1u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "1");
    carousel_unknown_reply(test, &want);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    carousel_next_want(test, &want, CHANNELS_OP_CHECK, "item2");
    done = bench_make_done(want.call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &present_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    check_carousel_ready(test, "item2", 2u, 3u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "2");
}

static void t_chan_carousel_item_that_is_not_there_is_made_again(ctest_t *test) {
    outcall_want want;
    channels_done_arg absent_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_ABSENT};
    outcall_done done;
    carousel_open_quota_done(test, &want);
    carousel_item_answer(test, &want, "item1", 1u);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "1");
    carousel_unknown_reply(test, &want);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    carousel_next_want(test, &want, CHANNELS_OP_CHECK, "item2");
    done = bench_make_done(want.call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &absent_arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
}

static void t_chan_carousel_unknown_container_without_id_never_repeats(ctest_t *test) {
    outcall_want want;
    channels_ended ended;
    channels_alert alert;
    outcall_done done;
    carousel_open_quota_done(test, &want);
    done = bench_make_done(want.call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_BAD_ANSWER);
    done.http_status = 500;
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_UNKNOWN);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_chan_carousel_not_sent_retry_redoes_container(ctest_t *test) {
    outcall_want want;
    channels_ended ended;
    channels_done_arg not_sent = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done;
    carousel_open_quota_done(test, &want);
    done = bench_make_done(want.call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_UNREACHABLE);
    done = bench_done_with_arg(&done, &not_sent);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_RETRY);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
}

static void t_chan_carousel_single_image_uses_single_container(ctest_t *test) {
    outcall_want want;
    channels_ended ended;
    channels_done_arg container_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = 1,
                                       .remote_id_bytes = 4, .remote_id = "ctr1"};
    outcall_done done;
    carousel_open_quota_done(test, &want);
    carousel_next_want(test, &want, CHANNELS_OP_SEND, "");
    done = bench_make_done(want.call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &container_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTAINER_READY);
    CHECK_EQ_U64(test, ended.remote_id_bytes, 4);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CAROUSEL_ITEM_READY), 0);
    CHECK(test, bench_tick(0));
    carousel_next_want(test, &want, CHANNELS_OP_PUBLISH_STEP, "ctr1");
}

CTEST_SUITE("chan_sync_carousel",
            {"carousel_unknown_item_status_resolves", t_chan_carousel_unknown_item_status_resolves},
            {"carousel_item_that_is_not_there_is_made_again", t_chan_carousel_item_that_is_not_there_is_made_again},
            {"carousel_full_flow", t_chan_carousel_full_flow},
            {"carousel_unknown_container_without_id_never_repeats",
             t_chan_carousel_unknown_container_without_id_never_repeats},
            {"carousel_not_sent_retry_redoes_container", t_chan_carousel_not_sent_retry_redoes_container},
            {"carousel_single_image_uses_single_container", t_chan_carousel_single_image_uses_single_container})
