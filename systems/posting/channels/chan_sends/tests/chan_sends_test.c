#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"

enum {
    SENDS_START_S = 1769889600
};

static chan_sends_state sends_state;

static void sends_id(uint8_t pub_id[CHANNELS_ID_BYTES], uint32_t number) {
    memset(pub_id, 0x51, CHANNELS_ID_BYTES);
    memcpy(pub_id, &number, sizeof number);
}

static void sends_start(uint32_t number, uint16_t operation, int64_t time_us) {
    channels_started event = {.call = 1u, .operation = operation, .channel = 3u};
    unsigned char payload[sizeof event];
    ev_head head = {.kind = CHANNELS_STARTED, .len = sizeof event, .seq = 1u, .time_us = time_us};
    sends_id(event.pub_id, number);
    memcpy(payload, &event, sizeof event);
    chan_sends_module.selectors[0].folds[0].fold(&sends_state, &head, payload);
}

static int64_t sends_from(uint32_t number) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    sends_id(pub_id, number);
    return chan_sends_from(&sends_state, pub_id);
}

static void t_sends_keep_the_start_less_five_minutes(ctest_t *test) {
    memset(&sends_state, 0, sizeof sends_state);
    CHECK_EQ_I64(test, sends_from(1u), 0);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)SENDS_START_S * 1000000 + 999999);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 300);
    CHECK_EQ_I64(test, sends_from(2u), 0);
    CHECK_EQ_I64(test, chan_sends_from(NULL, sends_state.rows[0].pub_id), 0);
}

static void t_sends_only_a_send_or_a_publish_counts(ctest_t *test) {
    memset(&sends_state, 0, sizeof sends_state);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)SENDS_START_S * 1000000);
    sends_start(1u, CHANNELS_OP_CHECK, (int64_t)(SENDS_START_S + 60) * 1000000);
    sends_start(1u, CHANNELS_OP_EDIT, (int64_t)(SENDS_START_S + 60) * 1000000);
    sends_start(1u, CHANNELS_OP_DELETE, (int64_t)(SENDS_START_S + 60) * 1000000);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 300);
    sends_start(2u, CHANNELS_OP_PUBLISH_STEP, (int64_t)(SENDS_START_S + 60) * 1000000);
    CHECK_EQ_I64(test, sends_from(2u), SENDS_START_S - 240);
}

static void t_sends_a_second_send_keeps_the_first_start(ctest_t *test) {
    memset(&sends_state, 0, sizeof sends_state);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)SENDS_START_S * 1000000);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)(SENDS_START_S + 7200) * 1000000);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 300);
    sends_start(1u, CHANNELS_OP_PUBLISH_STEP, (int64_t)(SENDS_START_S + 7260) * 1000000);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 300);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)(SENDS_START_S - 60) * 1000000);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 360);
    sends_start(1u, CHANNELS_OP_SEND, INT64_MIN);
    CHECK_EQ_I64(test, sends_from(1u), 0);
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)(SENDS_START_S + 7200) * 1000000);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S + 6900);
}

static void t_sends_the_oldest_makes_room_by_order_not_by_time(ctest_t *test) {
    memset(&sends_state, 0, sizeof sends_state);
    for (uint32_t number = 1; number <= CHAN_SENDS_CAP; number++) {
        sends_start(number, CHANNELS_OP_SEND, (int64_t)(SENDS_START_S - (int64_t)number) * 1000000);
    }
    sends_start(1u, CHANNELS_OP_SEND, (int64_t)SENDS_START_S * 1000000);
    sends_start(200u, CHANNELS_OP_SEND, (int64_t)SENDS_START_S * 1000000);
    CHECK_EQ_I64(test, sends_from(2u), 0);
    CHECK_EQ_I64(test, sends_from(1u), SENDS_START_S - 301);
    CHECK_EQ_I64(test, sends_from(3u), SENDS_START_S - 303);
    CHECK_EQ_I64(test, sends_from(200u), SENDS_START_S - 300);
    CHECK_EQ_U64(test, CHAN_SENDS_CAP, 128);
}

CTEST_SUITE("chan_sends",
            {"keep_the_start_less_five_minutes", t_sends_keep_the_start_less_five_minutes},
            {"only_a_send_or_a_publish_counts", t_sends_only_a_send_or_a_publish_counts},
            {"a_second_send_keeps_the_first_start", t_sends_a_second_send_keeps_the_first_start},
            {"the_oldest_makes_room_by_order_not_by_time", t_sends_the_oldest_makes_room_by_order_not_by_time})
