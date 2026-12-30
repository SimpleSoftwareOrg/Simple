#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { ROOM_SENDS = 48, ROOM_ALL = 64 };

static outcall_want room_want;

static void room_tick(ctest_t *test) {
    CHECK(test, bench_tick(0));
    (void)bench_find_output(CHANNELS_OUTCALL_WANT, 0, &room_want, sizeof room_want);
}

static void room_fill(ctest_t *test, uint32_t count) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(1, 0));
    for (uint32_t num = 1; num <= count; num++) CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
}

static void room_delete(ctest_t *test, uint32_t num, uint8_t channel) {
    editorial_pub_follow_op event = {.revision = 1, .operation = EDITORIAL_FOLLOW_OP_DELETE, .channel = channel,
                                     .remote_id_bytes = 2};
    unsigned char room[sizeof event + 2];
    bench_make_id(event.pub_id, num);
    bench_make_id(event.old_pub_id, num);
    bench_make_id(event.post_id, num);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "42", 2);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
}

static void room_finish_one(ctest_t *test) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done;
    done = bench_make_done(room_want.call, 1, room_want.operation, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static bool room_told(uint32_t nth, uint8_t channel, uint16_t operation) {
    static const uint8_t none[CHANNELS_ID_BYTES];
    channels_ended ended;
    if (!bench_find_output(CHANNELS_ENDED, nth, &ended, sizeof ended)) return false;
    return ended.result == CHANNELS_RESULT_QUEUE_BUSY && ended.call == 0 && ended.channel == channel &&
           ended.operation == operation && memcmp(ended.pub_id, none, sizeof none) == 0;
}

static void t_room_a_change_waits_for_its_order(ctest_t *test) {
    editorial_pub_due due = {.revision = 2, .channel = 1, .mode = EDITORIAL_MODE_API};
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(1, 0));
    CHECK(test, bench_set_switch(1, 1));
    bench_make_id(due.pub_id, 7);
    bench_make_id(due.post_id, 7);
    CHECK(test, chan_sync_bench_step(BENCH_PUB_DUE_KIND, &due, sizeof due));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
    room_tick(test);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 0);
    room_delete(test, 7, 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    room_tick(test);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, room_want.operation, CHANNELS_OP_DELETE);
}

static void t_room_sixteen_places_are_kept_for_edits_and_deletes(ctest_t *test) {
    room_fill(test, ROOM_SENDS + 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 48);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 1);
    for (uint32_t num = 1; num <= 8; num++) room_delete(test, 1000 + num, 2);
    for (uint32_t num = 1; num <= 7; num++) room_delete(test, 2000 + num, 3);
    room_delete(test, 1, 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 8);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 3).total, 7);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 1);
    room_delete(test, 3000, 2);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 8);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 2);
}

static void t_room_one_channel_holds_15_edits_and_deletes(ctest_t *test) {
    room_fill(test, 0);
    for (uint32_t num = 1; num <= 15; num++) room_delete(test, 1000 + num, 2);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 0);
    room_delete(test, 1016, 2);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 15);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 1);
    room_delete(test, 2001, 3);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 3).total, 1);
}

static void t_room_a_repeated_delete_keeps_its_place_and_wait(ctest_t *test) {
    static chan_sync_item before;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done;
    room_fill(test, 0);
    CHECK(test, bench_set_switch(1, 1));
    room_delete(test, 1001, 1);
    room_tick(test);
    done = bench_make_done(room_want.call, 1, room_want.operation, OUTCALL_OUTCOME_UNREACHABLE);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    before = chan_sync_bench_book()->items[0];
    CHECK(test, before.wait_s > 0);
    room_delete(test, 1001, 1);
    CHECK_EQ_MEM(test, &chan_sync_bench_book()->items[0], sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
}

static void t_room_a_full_queue_says_nothing_until_there_is_room(ctest_t *test) {
    room_fill(test, ROOM_SENDS + 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    CHECK_EQ_U64(test, chan_sync_bench_wakes(), 0);
}

static void t_room_is_told_once_when_a_place_is_free(ctest_t *test) {
    room_fill(test, ROOM_SENDS + 1);
    CHECK(test, bench_set_switch(1, 1));
    room_tick(test);
    room_finish_one(test);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK(test, room_told(0, 1, CHANNELS_OP_SEND));
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].fail_streak, 0);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[0].last_fail_set, 0);
    CHECK(test, chan_sync_bench_refold());
    CHECK(test, bench_tick(120));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
}

static void t_room_is_told_at_most_once_a_minute(ctest_t *test) {
    room_fill(test, ROOM_SENDS + 1);
    CHECK(test, bench_set_switch(1, 1));
    room_tick(test);
    room_finish_one(test);
    room_tick(test);
    CHECK(test, bench_queue_pub(301, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(302, 1, EDITORIAL_MODE_API));
    room_finish_one(test);
    CHECK(test, bench_tick(58));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK(test, room_told(0, 1, CHANNELS_OP_SEND));
}

static void t_room_for_a_delete_is_told_apart(ctest_t *test) {
    room_fill(test, 0);
    for (uint32_t num = 1; num <= 16; num++) room_delete(test, 1000 + num, 1);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 1);
    CHECK(test, bench_set_switch(1, 1));
    room_tick(test);
    room_finish_one(test);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK(test, room_told(0, 1, CHANNELS_OP_EDIT));
}

static void t_room_every_channel_that_lost_is_told(ctest_t *test) {
    room_fill(test, ROOM_SENDS + 40);
    for (uint32_t num = 501; num <= 540; num++) CHECK(test, bench_queue_pub(num, 2, EDITORIAL_MODE_API));
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 80);
    CHECK(test, bench_set_switch(1, 1));
    room_tick(test);
    room_finish_one(test);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK(test, room_told(0, 1, CHANNELS_OP_SEND));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK(test, room_told(0, 2, CHANNELS_OP_SEND));
}

static void t_room_a_stopped_channel_leaves_a_share_to_each_other(ctest_t *test) {
    room_fill(test, 0);
    for (uint8_t channel = 2; channel <= 5; channel++) CHECK(test, bench_set_gap(channel, 0));
    for (uint32_t num = 1; num <= 60; num++) CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 36);
    for (uint32_t num = 101; num <= 120; num++) CHECK(test, bench_queue_pub(num, 2, EDITORIAL_MODE_API));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 3);
    for (uint32_t num = 201; num <= 203; num++) CHECK(test, bench_queue_pub(num, 5, EDITORIAL_MODE_API));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 5).total, 3);
    for (uint32_t num = 1; num <= 20; num++) room_delete(test, 1000 + num, 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 48);
    room_delete(test, 2001, 3);
    room_delete(test, 2002, 3);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 3).total, 1);
}

static void t_room_a_channel_with_a_share_left_still_sends(ctest_t *test) {
    room_fill(test, 0);
    CHECK(test, bench_set_gap(2, 0));
    CHECK(test, bench_set_switch(2, 1));
    for (uint32_t num = 1; num <= 60; num++) CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(101, 2, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_room_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, CHAN_SYNC_QUEUE_CAP, ROOM_ALL);
    CHECK_EQ_U64(test, CHAN_SYNC_FOLLOW_PLACES, 16);
    CHECK_EQ_U64(test, CHAN_SYNC_FOLLOW_MOST, 15);
    CHECK_EQ_U64(test, CHAN_SYNC_ROOM_HOLD_S, 60);
}

CTEST_SUITE("chan_sync_room",
            {"a_change_waits_for_its_order", t_room_a_change_waits_for_its_order},
            {"sixteen_places_are_kept_for_edits_and_deletes", t_room_sixteen_places_are_kept_for_edits_and_deletes},
            {"one_channel_holds_15_edits_and_deletes", t_room_one_channel_holds_15_edits_and_deletes},
            {"a_repeated_delete_keeps_its_place_and_wait", t_room_a_repeated_delete_keeps_its_place_and_wait},
            {"a_full_queue_says_nothing_until_there_is_room", t_room_a_full_queue_says_nothing_until_there_is_room},
            {"is_told_once_when_a_place_is_free", t_room_is_told_once_when_a_place_is_free},
            {"is_told_at_most_once_a_minute", t_room_is_told_at_most_once_a_minute},
            {"for_a_delete_is_told_apart", t_room_for_a_delete_is_told_apart},
            {"every_channel_that_lost_is_told", t_room_every_channel_that_lost_is_told},
            {"a_stopped_channel_leaves_a_share_to_each_other", t_room_a_stopped_channel_leaves_a_share_to_each_other},
            {"a_channel_with_a_share_left_still_sends", t_room_a_channel_with_a_share_left_still_sends},
            {"limits_are_pinned", t_room_limits_are_pinned})
