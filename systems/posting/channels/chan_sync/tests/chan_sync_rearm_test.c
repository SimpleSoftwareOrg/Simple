#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static void chan_sync_rearm_open_send(ctest_t *test, outcall_want *send) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1u, 1u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1u, 1u));
    CHECK(test, bench_queue_pub(140u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, send, sizeof *send));
}

static void chan_sync_rearm_capture(ctest_t *test, const outcall_want *send) {
    channels_done_arg auth_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_REFRESH};
    channels_done_arg cap_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED};
    outcall_want refresh;
    outcall_done done = bench_make_done(send->call, 1u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_UNAUTHORIZED);
    done.http_status = 401;
    done = bench_done_with_arg(&done, &auth_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &refresh, sizeof refresh));
    CHECK_EQ_U64(test, refresh.operation, CHANNELS_OP_TOKEN_REFRESH);
    done = bench_make_done(refresh.call, 1u, CHANNELS_OP_TOKEN_REFRESH, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &cap_arg);
    CHECK(test, bench_answer(&done));
}

static void chan_sync_rearm_next_send(ctest_t *test, outcall_want *next) {
    CHECK(test, bench_queue_pub(141u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, next, sizeof *next));
}

typedef struct chan_sync_rearm_reply {
    uint16_t status;
    uint8_t outcome;
    uint8_t flags;
    uint8_t attempts;
} chan_sync_rearm_reply;

static void chan_sync_rearm_answer(ctest_t *test, const outcall_want *next, const chan_sync_rearm_reply *reply) {
    channels_done_arg arg = {.flags = reply->flags};
    outcall_done done = bench_make_done(next->call, 1u, CHANNELS_OP_SEND, reply->outcome);
    done.http_status = reply->status;
    done.attempts = reply->attempts;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void t_chan_sync_rearm_rate_limited_clears_used(ctest_t *test) {
    outcall_want next;
    chan_sync_rearm_reply reply = {.status = 429u, .outcome = OUTCALL_OUTCOME_LIMITED,
                                   .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1u};
    chan_sync_rearm_open_send(test, &next);
    chan_sync_rearm_capture(test, &next);
    chan_sync_rearm_next_send(test, &next);
    chan_sync_rearm_answer(test, &next, &reply);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 0u);
}

static void t_chan_sync_rearm_local_refusal_keeps_used(ctest_t *test) {
    outcall_want next;
    chan_sync_rearm_reply reply = {.status = 0u, .outcome = OUTCALL_OUTCOME_REFUSED,
                                   .flags = CHANNELS_DONE_FLAG_NOT_SENT, .attempts = 1u};
    chan_sync_rearm_open_send(test, &next);
    chan_sync_rearm_capture(test, &next);
    chan_sync_rearm_next_send(test, &next);
    chan_sync_rearm_answer(test, &next, &reply);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 1u);
}

static void t_chan_sync_rearm_queue_busy_keeps_used(ctest_t *test) {
    outcall_want next;
    chan_sync_rearm_reply reply = {.status = 0u, .outcome = OUTCALL_OUTCOME_LIMITED,
                                   .flags = CHANNELS_DONE_FLAG_NOT_SENT, .attempts = 0u};
    chan_sync_rearm_open_send(test, &next);
    chan_sync_rearm_capture(test, &next);
    chan_sync_rearm_next_send(test, &next);
    chan_sync_rearm_answer(test, &next, &reply);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 1u);
}

CTEST_SUITE("chan_sync_rearm",
            {"rate_limited_clears_used", t_chan_sync_rearm_rate_limited_clears_used},
            {"local_refusal_keeps_used", t_chan_sync_rearm_local_refusal_keeps_used},
            {"queue_busy_keeps_used", t_chan_sync_rearm_queue_busy_keeps_used})
