#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

enum { GATE_ASKED = 1000 };

static const int64_t GATE_SECOND = 1000000;
static const uint8_t GATE_PUB[CHANNELS_ID_BYTES] = {1, 2, 3};
static const uint8_t GATE_OTHER[CHANNELS_ID_BYTES] = {4};

static chan_sync_picture gate_row(uint8_t tries, uint8_t said) {
    chan_sync_picture row = {.asked_us = GATE_ASKED * GATE_SECOND, .said_us = (GATE_ASKED + 10) * GATE_SECOND, .tries = tries,
                             .said = said};
    memcpy(row.pub_id, GATE_PUB, sizeof row.pub_id);
    return row;
}

static chan_sync_picture_step gate_at(uint8_t tries, uint8_t said, int64_t second) {
    const chan_sync_picture row = gate_row(tries, said);
    return chan_sync_picture_gate(&row, GATE_PUB, second * GATE_SECOND);
}

static void t_gate_no_row_or_another_publication_asks(ctest_t *test) {
    chan_sync_picture row = {0};
    CHECK_EQ_I64(test, chan_sync_picture_gate(&row, GATE_PUB, GATE_SECOND), CHAN_PICTURE_ASK);
    row = gate_row(1, CHANNELS_PICTURE_SAME);
    CHECK_EQ_I64(test, chan_sync_picture_gate(&row, GATE_OTHER, (GATE_ASKED + 11) * GATE_SECOND), CHAN_PICTURE_ASK);
}

static void t_gate_no_answer_holds_for_a_minute(ctest_t *test) {
    CHECK_EQ_I64(test, gate_at(1, 0, GATE_ASKED), CHAN_PICTURE_HOLD);
    CHECK_EQ_I64(test, gate_at(1, 0, GATE_ASKED + 59), CHAN_PICTURE_HOLD);
    CHECK_EQ_I64(test, gate_at(1, 0, GATE_ASKED + 60), CHAN_PICTURE_ASK);
    CHECK_EQ_I64(test, gate_at(1, 0, GATE_ASKED + 61), CHAN_PICTURE_ASK);
    CHECK_EQ_I64(test, gate_at(5, 0, GATE_ASKED + 59), CHAN_PICTURE_HOLD);
    CHECK_EQ_I64(test, gate_at(5, 0, GATE_ASKED + 60), CHAN_PICTURE_UNCHECKED);
}

static void t_gate_silent_waits_and_gives_up_after_five(ctest_t *test) {
    CHECK_EQ_I64(test, gate_at(4, CHANNELS_PICTURE_SILENT, GATE_ASKED + 59), CHAN_PICTURE_HOLD);
    CHECK_EQ_I64(test, gate_at(4, CHANNELS_PICTURE_SILENT, GATE_ASKED + 60), CHAN_PICTURE_ASK);
    CHECK_EQ_I64(test, gate_at(4, CHANNELS_PICTURE_SILENT, GATE_ASKED + 61), CHAN_PICTURE_ASK);
    CHECK_EQ_I64(test, gate_at(5, CHANNELS_PICTURE_SILENT, GATE_ASKED + 1), CHAN_PICTURE_UNCHECKED);
}

static void t_gate_same_stays_good_for_a_minute(ctest_t *test) {
    CHECK_EQ_I64(test, gate_at(1, CHANNELS_PICTURE_SAME, GATE_ASKED + 10), CHAN_PICTURE_GO);
    CHECK_EQ_I64(test, gate_at(1, CHANNELS_PICTURE_SAME, GATE_ASKED + 69), CHAN_PICTURE_GO);
    CHECK_EQ_I64(test, gate_at(1, CHANNELS_PICTURE_SAME, GATE_ASKED + 70), CHAN_PICTURE_GO);
    CHECK_EQ_I64(test, gate_at(1, CHANNELS_PICTURE_SAME, GATE_ASKED + 71), CHAN_PICTURE_ASK);
}

static void t_gate_replaced_and_missing_refuse_at_any_age(ctest_t *test) {
    CHECK_EQ_I64(test, gate_at(1, CHANNELS_PICTURE_REPLACED, GATE_ASKED + 9000), CHAN_PICTURE_REPLACED);
    CHECK_EQ_I64(test, gate_at(5, CHANNELS_PICTURE_MISSING, GATE_ASKED + 9000), CHAN_PICTURE_GONE);
}

static void gate_want(chan_sync_picture *row, const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t second) {
    const ev_head head = {.time_us = second * GATE_SECOND};
    channels_picture_wanted wanted = {.since_utc = 1, .channel = 1};
    memcpy(wanted.pub_id, pub_id, sizeof wanted.pub_id);
    chan_sync_picture_on_wanted(row, &head, &wanted);
}

static void gate_say(chan_sync_picture *row, const uint8_t pub_id[CHANNELS_ID_BYTES], uint8_t said) {
    const ev_head head = {.time_us = (GATE_ASKED + 1) * GATE_SECOND};
    channels_picture_said event = {.channel = 1, .said = said};
    memcpy(event.pub_id, pub_id, sizeof event.pub_id);
    chan_sync_picture_on_said(row, &head, &event);
}

static void t_gate_tries_count_up_and_start_over(ctest_t *test) {
    chan_sync_picture row = {0};
    for (int64_t number = 0; number < 7; number++) gate_want(&row, GATE_PUB, GATE_ASKED + number);
    CHECK_EQ_U64(test, row.tries, CHAN_SYNC_PICTURE_TRIES);
    gate_say(&row, GATE_OTHER, CHANNELS_PICTURE_REPLACED);
    CHECK_EQ_U64(test, row.said, 0);
    gate_say(&row, GATE_PUB, CHANNELS_PICTURE_SAME);
    CHECK_EQ_U64(test, row.said, CHANNELS_PICTURE_SAME);
    gate_want(&row, GATE_PUB, GATE_ASKED + 80);
    CHECK_EQ_U64(test, row.tries, 1);
    CHECK_EQ_U64(test, row.said, 0);
    gate_want(&row, GATE_OTHER, GATE_ASKED + 90);
    CHECK_EQ_U64(test, row.tries, 1);
}

static void t_gate_a_refused_post_is_forgotten(ctest_t *test) {
    chan_sync_picture row = gate_row(5, CHANNELS_PICTURE_SILENT);
    channels_ended ended = {.result = CHANNELS_RESULT_CONTENT_REFUSED, .channel = 1};
    memcpy(ended.pub_id, GATE_OTHER, sizeof ended.pub_id);
    chan_sync_picture_on_ended(&row, &ended);
    CHECK_EQ_U64(test, row.tries, 5);
    memcpy(ended.pub_id, GATE_PUB, sizeof ended.pub_id);
    chan_sync_picture_on_ended(&row, &ended);
    CHECK_EQ_U64(test, row.tries, 0);
}

CTEST_SUITE("chan_sync_picture",
            {"no_row_or_another_publication_asks", t_gate_no_row_or_another_publication_asks},
            {"no_answer_holds_for_a_minute", t_gate_no_answer_holds_for_a_minute},
            {"silent_waits_and_gives_up_after_five", t_gate_silent_waits_and_gives_up_after_five},
            {"same_stays_good_for_a_minute", t_gate_same_stays_good_for_a_minute},
            {"replaced_and_missing_refuse_at_any_age", t_gate_replaced_and_missing_refuse_at_any_age},
            {"tries_count_up_and_start_over", t_gate_tries_count_up_and_start_over},
            {"a_refused_post_is_forgotten", t_gate_a_refused_post_is_forgotten})
