#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

_Static_assert(POSTING_MEDIA_OUTCOME_OK == OUTCALL_OUTCOME_OK, "outcome ok matches");
_Static_assert(POSTING_MEDIA_OUTCOME_REFUSED == OUTCALL_OUTCOME_REFUSED, "outcome refused matches");
_Static_assert(POSTING_MEDIA_OUTCOME_UNREACHABLE == OUTCALL_OUTCOME_UNREACHABLE, "outcome unreachable matches");
_Static_assert(POSTING_MEDIA_OUTCOME_TIMEOUT == OUTCALL_OUTCOME_TIMEOUT, "outcome timeout matches");
_Static_assert(POSTING_MEDIA_OUTCOME_BAD_ANSWER == OUTCALL_OUTCOME_BAD_ANSWER, "outcome bad answer matches");
_Static_assert(POSTING_MEDIA_OUTCOME_TOO_LARGE == OUTCALL_OUTCOME_TOO_LARGE, "outcome too large matches");
_Static_assert(POSTING_MEDIA_OUTCOME_UNAUTHORIZED == OUTCALL_OUTCOME_UNAUTHORIZED, "outcome unauthorized matches");
_Static_assert(POSTING_MEDIA_OUTCOME_LIMITED == OUTCALL_OUTCOME_LIMITED, "outcome limited matches");
_Static_assert(POSTING_MEDIA_OUTCOME_NOT_CONFIGURED == OUTCALL_OUTCOME_NOT_CONFIGURED, "outcome not configured matches");
_Static_assert(POSTING_MEDIA_OUTCOME_UNKNOWN == OUTCALL_OUTCOME_UNKNOWN, "outcome unknown matches");
_Static_assert(POSTING_MEDIA_OUTCOME_LOST == OUTCALL_OUTCOME_LOST, "outcome lost matches");

static uint32_t append_ended_tail(const channels_ended *ended, const char *tail, unsigned char *buf) {
    memcpy(buf, ended, sizeof *ended);
    if (ended->remote_id_bytes > 0) memcpy(buf + sizeof *ended, tail, ended->remote_id_bytes);
    return (uint32_t)(sizeof *ended + ended->remote_id_bytes);
}

static void t_chan_sync_ended_remote_id_eight_bytes_is_ordinary(ctest_t *test) {
    channels_ended ended = {.channel = 5u, .call = 1u, .operation = CHANNELS_OP_CHECK, .attempt = 1u,
                            .result = CHANNELS_RESULT_LIVE, .step = CHANNELS_STEP_SINGLE,
                            .outcall_outcome = OUTCALL_OUTCOME_OK, .remote_id_bytes = 8};
    unsigned char buf[sizeof ended + 8];
    uint32_t len;
    const char *remote = NULL;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, 0));
    len = append_ended_tail(&ended, "quota123", buf);
    CHECK(test, chan_sync_bench_fold(CHANNELS_ENDED, buf, len));
    CHECK_EQ_U64(test, chan_sync_last_success_remote(chan_sync_bench_book(), 5u, &remote), 8u);
    CHECK_EQ_MEM(test, remote, 8u, "quota123", 8u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->quota.set, 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->quota.call, 0u);
}

static void t_chan_sync_ended_remote_id_thirty_four_bytes_is_ordinary(ctest_t *test) {
    static const char tail[] = "1234567890123456789012345678901234";
    channels_ended ended = {.channel = 5u, .call = 1u, .operation = CHANNELS_OP_SEND, .attempt = 1u,
                            .result = CHANNELS_RESULT_CONTAINER_READY, .step = CHANNELS_STEP_CONTAINER,
                            .outcall_outcome = OUTCALL_OUTCOME_OK, .remote_id_bytes = 34};
    unsigned char buf[sizeof ended + 34];
    uint32_t len;
    const char *remote = NULL;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    len = append_ended_tail(&ended, tail, buf);
    CHECK(test, chan_sync_bench_fold(CHANNELS_ENDED, buf, len));
    CHECK_EQ_U64(test, chan_sync_last_success_remote(chan_sync_bench_book(), 5u, &remote), 34u);
    CHECK_EQ_MEM(test, remote, 34u, tail, 34u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->quota.set, 0u);
}

static void fold_quota_read_fresh(ctest_t *test) {
    channels_quota_read reading = {.used = 0, .total = 100, .read_utc = BENCH_BASE_TIME_S, .channel = 5u};
    CHECK(test, chan_sync_bench_fold(CHANNELS_QUOTA_READ, &reading, sizeof reading));
}

static void fold_carousel_ready(ctest_t *test, uint32_t pub_number, uint8_t slot, const char *cid) {
    channels_carousel_item_ready ready;
    unsigned char buf[sizeof ready + CHANNELS_CAROUSEL_ID_MAX];
    size_t len = strlen(cid);
    memset(&ready, 0, sizeof ready);
    bench_make_id(ready.pub_id, pub_number);
    ready.channel = 5u;
    ready.slot = slot;
    ready.total = 3u;
    ready.container_id_bytes = (uint16_t)len;
    memcpy(buf, &ready, sizeof ready);
    memcpy(buf + sizeof ready, cid, len);
    CHECK(test, chan_sync_bench_fold(CHANNELS_CAROUSEL_ITEM_READY, buf, (uint32_t)(sizeof ready + len)));
}

static void t_chan_sync_quota_read_and_carousel_entry_drive_send(ctest_t *test) {
    outcall_want want;
    channels_call_arg arg;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(500u, 5u, EDITORIAL_MODE_API));
    fold_quota_read_fresh(test);
    fold_carousel_ready(test, 500u, 1u, "item1");
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.ref_bytes, 1u);
    CHECK_EQ_MEM(test, arg.ref, 1u, "1", 1u);
}

static void t_chan_sync_bad_carousel_ready_leaves_stage_unchanged(ctest_t *test) {
    outcall_want want;
    channels_call_arg arg;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(501u, 5u, EDITORIAL_MODE_API));
    fold_quota_read_fresh(test);
    fold_carousel_ready(test, 501u, 4u, "item1");
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.ref_bytes, 0u);
}

static void old_log_fold_started_and_live(ctest_t *test) {
    channels_started started = {.call = 1u, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = 1u,
                                .service = 1u, .step = CHANNELS_STEP_SINGLE};
    channels_ended ended = {.call = 1u, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = 1u,
                            .result = CHANNELS_RESULT_LIVE, .step = CHANNELS_STEP_SINGLE,
                            .outcall_outcome = OUTCALL_OUTCOME_OK, .remote_id_bytes = 7};
    unsigned char buf[sizeof(channels_ended) + 7];
    uint32_t len;
    bench_make_id(started.pub_id, 600u);
    CHECK(test, chan_sync_bench_fold(CHANNELS_STARTED, &started, sizeof started));
    memcpy(ended.pub_id, started.pub_id, CHANNELS_ID_BYTES);
    len = append_ended_tail(&ended, "remote7", buf);
    CHECK(test, chan_sync_bench_fold(CHANNELS_ENDED, buf, len));
}

static void t_chan_sync_old_log_without_new_entries_replays_same_state(ctest_t *test) {
    static chan_sync_book before;
    const char *remote = NULL;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1u, 1u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1u, 1u));
    CHECK(test, bench_queue_pub(600u, 1u, EDITORIAL_MODE_API));
    old_log_fold_started_and_live(test);
    CHECK_EQ_U64(test, chan_sync_last_success_remote(chan_sync_bench_book(), 1u, &remote), 7u);
    CHECK_EQ_MEM(test, remote, 7u, "remote7", 7u);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1u).total, 0u);
    before = *chan_sync_bench_book();
    CHECK(test, chan_sync_bench_refold());
    CHECK_EQ_I64(test, memcmp(&before, chan_sync_bench_book(), sizeof before), 0);
}

CTEST_SUITE("chan_sync_entries",
            {"ended_remote_id_eight_bytes_is_ordinary", t_chan_sync_ended_remote_id_eight_bytes_is_ordinary},
            {"ended_remote_id_thirty_four_bytes_is_ordinary",
             t_chan_sync_ended_remote_id_thirty_four_bytes_is_ordinary},
            {"quota_read_and_carousel_entry_drive_send", t_chan_sync_quota_read_and_carousel_entry_drive_send},
            {"bad_carousel_ready_leaves_stage_unchanged", t_chan_sync_bad_carousel_ready_leaves_stage_unchanged},
            {"old_log_without_new_entries_replays_same_state",
             t_chan_sync_old_log_without_new_entries_replays_same_state})
