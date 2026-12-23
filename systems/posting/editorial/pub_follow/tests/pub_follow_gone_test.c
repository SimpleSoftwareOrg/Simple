#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static uint8_t gone_pub[EDITORIAL_ID_BYTES];
static uint8_t gone_post[EDITORIAL_ID_BYTES];

static void gone_open(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(gone_post, 0x10u, 1u);
    pub_follow_bench_id(gone_pub, 0x30u, 1u);
    pub_follow_bench_id(event_id, 0x50u, 1u);
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_seed_post(gone_post, event_id, 1u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(gone_pub, gone_post, "900");
    pub_follow_bench_pubs()->records[0].is_number_answered = 1u;
}

static uint32_t gone_closes(ctest_t *test, uint8_t checks, editorial_pub_follow_closed *closed) {
    channels_gone gone = {.gone_utc = 1800000000, .channel = 1u, .absent_count = checks};
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    memcpy(gone.pub_id, gone_pub, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_GONE, &gone, sizeof gone), EVTEST_OK);
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != EDITORIAL_PUB_FOLLOW_CLOSED) continue;
        memcpy(closed, payload, sizeof *closed);
        found++;
    }
    return found;
}

static void t_a_certain_gone_closes_the_message(ctest_t *test) {
    editorial_pub_follow_closed closed = {0};
    gone_open(test);
    CHECK_EQ_U64(test, gone_closes(test, CHANNELS_GONE_CERTAIN_CHECKS, &closed), 1u);
    CHECK_EQ_U64(test, closed.reason, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, gone_pub, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, closed.post_id, EDITORIAL_ID_BYTES, gone_post, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, gone_closes(test, CHANNELS_GONE_CERTAIN_CHECKS, &closed), 0u);
}

static void t_a_look_that_did_not_find_it_closes_nothing(ctest_t *test) {
    editorial_pub_follow_closed closed = {0};
    gone_open(test);
    CHECK_EQ_U64(test, gone_closes(test, 2u, &closed), 0u);
}

static void t_another_destination_since_the_send_closes_nothing(ctest_t *test) {
    editorial_pub_follow_closed closed = {0};
    gone_open(test);
    pub_follow_bench_move_place(gone_post);
    CHECK_EQ_U64(test, gone_closes(test, CHANNELS_GONE_CERTAIN_CHECKS, &closed), 0u);
}

static void t_a_number_the_service_never_answered_closes_nothing(ctest_t *test) {
    editorial_pub_follow_closed closed = {0};
    gone_open(test);
    pub_follow_bench_pubs()->records[0].is_number_answered = 0u;
    CHECK_EQ_U64(test, gone_closes(test, CHANNELS_GONE_CERTAIN_CHECKS, &closed), 0u);
}

static void t_a_corrected_message_keeps_the_answer_of_its_send(ctest_t *test) {
    editorial_pub_follow_closed closed = {0};
    gone_open(test);
    pub_follow_bench_id(gone_pub, 0x30u, 2u);
    pub_follow_bench_seed_pub_rev(gone_pub, gone_post, 2u, "900");
    CHECK_EQ_U64(test, gone_closes(test, CHANNELS_GONE_CERTAIN_CHECKS, &closed), 1u);
}

CTEST_SUITE("pub_follow_gone",
            {"a_number_the_service_never_answered_closes_nothing", t_a_number_the_service_never_answered_closes_nothing},
            {"a_corrected_message_keeps_the_answer_of_its_send", t_a_corrected_message_keeps_the_answer_of_its_send},
            {"a_certain_gone_closes_the_message", t_a_certain_gone_closes_the_message},
            {"a_look_that_did_not_find_it_closes_nothing", t_a_look_that_did_not_find_it_closes_nothing},
            {"another_destination_since_the_send_closes_nothing", t_another_destination_since_the_send_closes_nothing})
