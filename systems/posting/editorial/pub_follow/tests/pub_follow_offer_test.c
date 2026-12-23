#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { FOLLOW_OFFER_REMOTE = 6 };

static const char follow_offer_remote[] = "remote";

static bool follow_offer_wait(uint32_t num, uint8_t channel) {
    editorial_pub_follow_op operation = {.revision = 2u, .operation = EDITORIAL_FOLLOW_OP_DELETE, .channel = channel,
                                         .remote_id_bytes = FOLLOW_OFFER_REMOTE};
    unsigned char room[sizeof operation + FOLLOW_OFFER_REMOTE];
    pub_follow_bench_id(operation.pub_id, 0x30u, num);
    pub_follow_bench_id(operation.old_pub_id, 0x30u, num);
    pub_follow_bench_id(operation.post_id, 0x10u, num);
    memcpy(room, &operation, sizeof operation);
    memcpy(room + sizeof operation, follow_offer_remote, FOLLOW_OFFER_REMOTE);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, room, sizeof room) == EVTEST_OK;
}

static void follow_offer_open(ctest_t *test) {
    CHECK(test, pub_follow_bench_open());
    for (uint32_t num = 1; num <= 20u; num++) CHECK(test, follow_offer_wait(num, num == 2u ? 2u : 1u));
}

static void t_follow_offer_room_brings_the_first_16_waiting(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    editorial_pub_follow_op second;
    uint8_t expected[EDITORIAL_ID_BYTES];
    ev_head head;
    const unsigned char *payload = NULL;
    follow_offer_open(test);
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 16u);
    CHECK(test, pub_follow_bench_output(1u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_PUB_FOLLOW_OP);
    memcpy(&second, payload, sizeof second);
    pub_follow_bench_id(expected, 0x30u, 3u);
    CHECK_EQ_MEM(test, second.pub_id, EDITORIAL_ID_BYTES, expected, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, second.channel, 1u);
    CHECK_EQ_U64(test, second.operation, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK_EQ_U64(test, second.revision, 2u);
    CHECK_EQ_MEM(test, payload + sizeof second, head.len - (uint32_t)sizeof second, follow_offer_remote, FOLLOW_OFFER_REMOTE);
    CHECK_EQ_U64(test, pub_follow_bench_follow()->action_count, 20u);
}

static void t_follow_offer_another_end_without_a_post_brings_nothing(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY, .call = 7u};
    follow_offer_open(test);
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    ended.call = 0u;
    ended.result = CHANNELS_RESULT_RETRY;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

CTEST_SUITE("pub_follow_offer",
            {"room_brings_the_first_16_waiting", t_follow_offer_room_brings_the_first_16_waiting},
            {"another_end_without_a_post_brings_nothing", t_follow_offer_another_end_without_a_post_brings_nothing})
