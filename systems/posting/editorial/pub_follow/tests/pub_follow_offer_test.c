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
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(pub_id, 0x30u, num);
    pub_follow_bench_id(post_id, 0x10u, num);
    pub_follow_bench_seed_pub_channel(pub_id, post_id, channel, follow_offer_remote);
    pub_follow_bench_id(operation.pub_id, 0x30u, num);
    pub_follow_bench_id(operation.old_pub_id, 0x30u, num);
    pub_follow_bench_id(operation.post_id, 0x10u, num);
    memcpy(room, &operation, sizeof operation);
    memcpy(room + sizeof operation, follow_offer_remote, FOLLOW_OFFER_REMOTE);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, room, sizeof room) == EVTEST_OK;
}

static void follow_offer_open(ctest_t *test) {
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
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

static uint32_t follow_offer_count(uint16_t kind, void *dest, size_t bytes) {
    uint32_t seen = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != kind) continue;
        if (seen == 0u) memcpy(dest, payload, bytes);
        seen += 1u;
    }
    return seen;
}

static void t_follow_offer_at_another_place_goes_to_a_person(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    static const uint8_t reasons[] = {EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, EDITORIAL_FOLLOW_ALERT_CHANGED};
    editorial_pub_follow_op offered;
    editorial_pub_follow_alert alert = {0};
    editorial_pub_failed_report report = {0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(post_id, 0x10u, 1u);
    for (uint32_t edits = 0; edits < 2u; edits++) {
        follow_offer_open(test);
        pub_follow_bench_move_place(post_id);
        if (edits != 0u) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 15u);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, reasons[edits]);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), edits);
    }
    CHECK_EQ_U64(test, report.outcome, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, report.actor, EDITORIAL_PUB_ACTOR_SYSTEM);
}

static void t_follow_offer_gives_up_one_change_a_step_and_tells_of_all(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    editorial_pub_follow_alert alert = {0};
    editorial_pub_failed_report report = {0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    follow_offer_open(test);
    for (uint32_t num = 1u; num <= 4u; num++) {
        pub_follow_bench_id(post_id, 0x10u, num);
        pub_follow_bench_move_place(post_id);
        pub_follow_bench_follow()->actions[num - 1u].operation = CHANNELS_OP_EDIT;
    }
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 3u);
    CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), 1u);
    CHECK_EQ_MEM(test, report.pub_id, EDITORIAL_ID_BYTES, pub_follow_bench_follow()->actions[0].pub_id, EDITORIAL_ID_BYTES);
}

static void t_follow_offer_a_call_refused_at_another_place_says_so(ctest_t *test) {
    static const uint8_t reasons[2][2] = {{EDITORIAL_FOLLOW_ALERT_FAILED, EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED},
                                          {EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, EDITORIAL_FOLLOW_ALERT_CHANGED}};
    editorial_pub_follow_alert alert = {0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(post_id, 0x10u, 1u);
    for (uint32_t row = 0; row < 4u; row++) {
        uint8_t operation = row % 2u != 0 ? CHANNELS_OP_EDIT : CHANNELS_OP_DELETE;
        channels_ended ended = {.operation = operation, .channel = 1u,
                                .result = CHANNELS_RESULT_CONTENT_REFUSED, .call = 7u};
        follow_offer_open(test);
        pub_follow_bench_follow()->actions[0].operation = operation;
        pub_follow_bench_id(ended.pub_id, 0x30u, 1u);
        if (row >= 2u) pub_follow_bench_move_place(post_id);
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, reasons[row / 2u][row % 2u]);
    }
}

static void t_follow_offer_a_late_refusal_changes_nothing_that_a_person_has(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_DELETE, .channel = 1u, .result = CHANNELS_RESULT_CONTENT_REFUSED, .call = 7u};
    pub_follow_action *action = &pub_follow_bench_follow()->actions[0];
    pub_follow_bench_id(ended.pub_id, 0x30u, 1u);
    for (uint32_t row = 0; row < 4u; row++) {
        uint8_t status = row % 2u != 0u ? PUB_FOLLOW_STATUS_WITHDRAWN : PUB_FOLLOW_STATUS_FAILED;
        uint8_t reason = row >= 2u ? EDITORIAL_FOLLOW_ALERT_PERSON : EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
        follow_offer_open(test);
        action->status = status;
        action->reason = reason;
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
        CHECK_EQ_U64(test, action->status, status);
        CHECK_EQ_U64(test, action->reason, reason);
    }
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

static void t_follow_offer_of_a_typed_number_goes_to_a_person(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    static const uint8_t reasons[] = {EDITORIAL_FOLLOW_ALERT_PERSON, EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED};
    editorial_pub_follow_op offered;
    editorial_pub_follow_alert alert = {0};
    editorial_pub_failed_report report = {0};
    for (uint32_t edits = 0; edits < 2u; edits++) {
        follow_offer_open(test);
        pub_follow_bench_pubs()->records[0].due_utc = 1800000000;
        pub_follow_bench_pubs()->records[0].is_number_typed = 1u;
        if (edits != 0u) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 15u);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, reasons[edits]);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), edits);
    }
}

static void t_follow_offer_of_a_lost_right_goes_to_a_person(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    static const uint16_t left[] = {EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_CHAN_CAN_DELETE};
    static const uint8_t reasons[] = {EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE, EDITORIAL_FOLLOW_ALERT_CHANGED};
    editorial_pub_follow_op offered;
    editorial_pub_follow_alert alert = {0};
    editorial_pub_failed_report report = {0};
    for (uint32_t edits = 0; edits < 2u; edits++) {
        CHECK(test, pub_follow_bench_open() && follow_offer_wait(1u, 1u));
        if (edits != 0u) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        pub_follow_bench_set_channel(1u, left[edits]);
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 0u);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, reasons[edits]);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), edits);
        CHECK_EQ_U64(test, pub_follow_bench_follow()->actions[0].status == PUB_FOLLOW_STATUS_FAILED, edits == 0u);
    }
}

static void t_follow_offer_on_a_channel_worked_by_hand_goes_to_a_person(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    static const uint8_t reasons[] = {EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE, EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED};
    editorial_pub_follow_op offered;
    editorial_pub_follow_alert alert = {0};
    for (uint32_t row = 0; row < 4u; row++) {
        CHECK(test, pub_follow_bench_open() && follow_offer_wait(1u, 1u));
        if (row % 2u != 0u) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
        pub_follow_bench_pubs()->records[0].mode = EDITORIAL_MODE_API;
        pub_follow_bench_content()->channels[0].mode = row < 2u ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_DESK;
        pub_follow_bench_content()->channels[0].desc.mode = pub_follow_bench_content()->channels[0].mode;
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 0u);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, reasons[row % 2u]);
    }
}

static void t_follow_offer_of_a_change_nobody_wants_any_more_ends(ctest_t *test) {
    static const uint32_t revisions[] = {2u, 2u, 3u, 2u, 2u};
    static const uint8_t states[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_POST_DRAFT,
                                     EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_STALE_STATE};
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    editorial_pub_follow_op offered;
    editorial_pub_follow_alert alert;
    editorial_pub_failed_report report;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(post_id, 0x10u, 1u);
    for (uint32_t row = 0; row < 10u; row++) {
        const bool is_edit = row < 5u;
        const uint32_t dead = is_edit && row != 0u ? 1u : 0u;
        CHECK(test, pub_follow_bench_open() && follow_offer_wait(1u, 1u));
        pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
        if (is_edit) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        pub_follow_bench_seed_post(post_id, post_id, revisions[row % 5u], states[row % 5u]);
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 1u - dead);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 0u);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), dead);
    }
}

static void t_follow_offer_of_a_change_after_the_end_of_the_event_ends(ctest_t *test) {
    static const int64_t AFTER_START_S[] = {-60, 60, 200000};
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_QUEUE_BUSY};
    editorial_pub_follow_op offered;
    editorial_pub_failed_report report;
    for (uint32_t row = 0; row < 6u; row++) {
        posting_content_state *content = pub_follow_bench_content();
        const uint32_t dead = row == 2u ? 1u : 0u;
        CHECK(test, pub_follow_bench_open() && follow_offer_wait(1u, 1u));
        pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
        if (row < 3u) pub_follow_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
        content->posts[0].event_start_utc = 1800000000;
        content->posts[0].older_live = 1u;
        content->times.has_newest = 1u;
        content->times.newest_us = (1800000000 + AFTER_START_S[row % 3u]) * 1000000;
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FOLLOW_OP, &offered, sizeof offered), 1u - dead);
        CHECK_EQ_U64(test, follow_offer_count(EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report), dead);
    }
}

CTEST_SUITE("pub_follow_offer",
            {"on_a_channel_worked_by_hand_goes_to_a_person", t_follow_offer_on_a_channel_worked_by_hand_goes_to_a_person},
            {"of_a_change_after_the_end_of_the_event_ends", t_follow_offer_of_a_change_after_the_end_of_the_event_ends},
            {"room_brings_the_first_16_waiting", t_follow_offer_room_brings_the_first_16_waiting},
            {"of_a_typed_number_goes_to_a_person", t_follow_offer_of_a_typed_number_goes_to_a_person},
            {"of_a_lost_right_goes_to_a_person", t_follow_offer_of_a_lost_right_goes_to_a_person},
            {"of_a_change_nobody_wants_any_more_ends", t_follow_offer_of_a_change_nobody_wants_any_more_ends},
            {"at_another_place_goes_to_a_person", t_follow_offer_at_another_place_goes_to_a_person},
            {"gives_up_one_change_a_step_and_tells_of_all", t_follow_offer_gives_up_one_change_a_step_and_tells_of_all},
            {"a_call_refused_at_another_place_says_so", t_follow_offer_a_call_refused_at_another_place_says_so},
            {"a_late_refusal_changes_nothing_that_a_person_has", t_follow_offer_a_late_refusal_changes_nothing_that_a_person_has},
            {"another_end_without_a_post_brings_nothing", t_follow_offer_another_end_without_a_post_brings_nothing})
