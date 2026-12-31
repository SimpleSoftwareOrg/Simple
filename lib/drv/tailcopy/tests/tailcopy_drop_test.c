#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/tailcopy/tests/tailcopy_kit.h"

enum {
    DROP_SET = TAILCOPY_KIT_SET_BASE,
    DROP_COPIES = TAILCOPY_KIT_COPIES,
    DROP_MASK = (1u << 1) | (1u << 2) | (1u << 3),
    DROP_TWO = (1u << 1) | (1u << 2),
    DROP_MINUTE = 60000,
    DROP_HOUR = 3600000
};

static tailcopy_kit_world world;
static listframe kept_frame;
static uint32_t seen_kinds[16];
static uint32_t seen_count;
static uint32_t dropped_replies;
static bool drop_first_greet;

static core_str_t cstr(const char *text) {
    return core_str_from_cstr(text);
}

static void record_dropped(uint32_t from, uint32_t into, const listframe *frame) {
    if (from == 2u && into == 1u && frame->kind == LISTFRAME_TAIL_AT && frame->body.tail_at.answer == LISTFRAME_TAIL_DROPPED) {
        dropped_replies++;
    }
}

static void record_send(uint32_t from, uint32_t into, const listframe *frame) {
    if (from == 1u && into == 2u && seen_count < 16u) {
        seen_kinds[seen_count++] = frame->kind;
    }
    if (drop_first_greet && from == 1u && into == 2u && frame->kind == LISTFRAME_TAIL_DROP) {
        drop_first_greet = false;
        world.cut[1][2] = true;
    }
}

static const tailcopy_kit_send_ops record_dropped_ops = {record_dropped};
static const tailcopy_kit_send_ops record_send_ops = {record_send};

static void t_r16_a_dropped_file_does_not_come_back(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("a"), (tailcopy_kit_blob){"hello\n", 6u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("a")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    tailcopy_kit_cut(&world, 1u, 2u, true);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/a"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 5000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_pass(&world, 60000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    CHECK(test, !tailcopy_kit_has(&world.disks[0], DROP_SET, cstr("a")));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_COPIES, cstr("sessions/1/a~1")));
}

static void t_r16_origin_on_peer_returns_and_drops(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[1], 1u);
    CHECK(test, tailcopy_kit_put(&world.disks[1], DROP_SET, cstr("b"), (tailcopy_kit_blob){"world\n", 6u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[1], 0u, cstr("b")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    tailcopy_kit_cut(&world, 1u, 2u, true);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/2/b"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 5000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    drop_first_greet = true;
    world.on_send = &record_send_ops;
    tailcopy_kit_cut(&world, 1u, 2u, false);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_pass(&world, 200u);
    world.cut[1][2] = false;
    tailcopy_kit_pass(&world, 60000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_SET, cstr("b")));
    CHECK(test, !tailcopy_kit_has(&world.disks[0], DROP_COPIES, cstr("sessions/2/b~1")));
}

static void t_open_drops_are_said_before_the_first_tail(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    seen_count = 0;
    world.on_send = &record_send_ops;
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/d1"), world.now_ms), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/d2"), world.now_ms), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/d3"), world.now_ms), TAILCOPY_OK);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("live"), (tailcopy_kit_blob){"hi\n", 3u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("live")), TAILCOPY_OK);
    (void)tailcopy_into(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[0], 2u);
    world.refuse_drop = 2u;
    CHECK_EQ_U64(test, tailcopy_turn(&world.copies[0], world.now_ms, 1000u), 1u);
    world.now_ms += 100u;
    (void)tailcopy_turn(&world.copies[0], world.now_ms, 1000u);
    CHECK(test, seen_count >= 4u);
    CHECK_EQ_U64(test, seen_kinds[0], LISTFRAME_TAIL_DROP);
    CHECK_EQ_U64(test, seen_kinds[1], LISTFRAME_TAIL_DROP);
    CHECK_EQ_U64(test, seen_kinds[2], LISTFRAME_TAIL_DROP);
    CHECK_EQ_U64(test, seen_kinds[3], LISTFRAME_TAIL);
}

static void t_a_note_kept_longer_elsewhere_deletes_nothing(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/a"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1000u);
    tailcopy_kit_jump(&world, 50u * DROP_MINUTE);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_jump(&world, 11u * DROP_MINUTE);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("a"), (tailcopy_kit_blob){"new\n", 4u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("a")), TAILCOPY_OK);
    tailcopy_kit_jump(&world, 9u * DROP_MINUTE);
    tailcopy_kit_cut(&world, 1u, 2u, true);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_jump(&world, 39u * DROP_MINUTE);
    CHECK(test, tailcopy_kit_has(&world.disks[0], DROP_SET, cstr("a")));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_COPIES, cstr("sessions/1/a~1")));
    tailcopy_kit_jump(&world, 2u * DROP_MINUTE);
    tailcopy_kit_pass(&world, 15000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], DROP_COPIES, cstr("sessions/1/a~1"), (tailcopy_kit_blob){"new\n", 4u}));
}

static void t_a_late_frame_makes_no_new_file(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("late"), (tailcopy_kit_blob){"abc\n", 4u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("late")), TAILCOPY_OK);
    world.keep_kind = LISTFRAME_TAIL;
    world.keep_from = 1u;
    world.keep_data = true;
    tailcopy_kit_pass(&world, 2500u);
    CHECK(test, world.has_kept);
    CHECK_EQ_I64(test, listframe_read(world.kept.bytes, world.kept.length, &kept_frame), LISTFRAME_OK);
    CHECK_EQ_U64(test, kept_frame.body.tail.last, 0u);
    CHECK_EQ_U64(test, kept_frame.body.tail.begin, 0u);
    CHECK(test, kept_frame.count > 0u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/late"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    dropped_replies = 0;
    world.on_send = &record_dropped_ops;
    tailcopy_kit_replay(&world);
    tailcopy_kit_replay(&world);
    tailcopy_kit_jump(&world, 59u * DROP_MINUTE);
    tailcopy_kit_replay(&world);
    CHECK_EQ_U64(test, dropped_replies, 3u);
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_COPIES, cstr("sessions/1/late~1")));
}

static void t_a_name_is_free_after_an_hour(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/free"), world.now_ms), TAILCOPY_OK);
    while (tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED) == 0u) {
        tailcopy_kit_pass(&world, 100u);
    }
    tailcopy_kit_jump(&world, 59u * DROP_MINUTE);
    tailcopy_kit_pass(&world, 59900u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("free")), TAILCOPY_DROPPED);
    tailcopy_kit_pass(&world, 100u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("free")), TAILCOPY_OK);
}

static void t_an_earlier_place_is_told_too(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_MASK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("mv"), (tailcopy_kit_blob){"data\n", 5u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("mv")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    (void)tailcopy_into(&world.copies[0], 3u);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/mv"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1000u);
    CHECK(test, !tailcopy_kit_has(&world.disks[0], DROP_SET, cstr("mv")));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_COPIES, cstr("sessions/1/mv~1")));
    CHECK(test, !tailcopy_kit_has(&world.disks[2], DROP_COPIES, cstr("sessions/1/mv~1")));
}

static void t_the_note_of_others_lives_as_long_as_the_drop(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_MASK);
    tailcopy_kit_connect_all(&world);
    tailcopy_kit_cut(&world, 1u, 3u, true);
    tailcopy_kit_cut(&world, 2u, 3u, true);
    CHECK(test, tailcopy_kit_put(&world.disks[2], DROP_SET, cstr("old"), (tailcopy_kit_blob){"keep\n", 5u}));
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/3/old"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_jump(&world, 3u * DROP_HOUR);
    (void)tailcopy_into(&world.copies[2], 2u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[2], 0u, cstr("old")), TAILCOPY_OK);
    tailcopy_kit_cut(&world, 2u, 3u, false);
    tailcopy_connected(&world.copies[1], 3u);
    tailcopy_connected(&world.copies[2], 2u);
    tailcopy_kit_pass(&world, 3000u);
    CHECK(test, tailcopy_kit_has(&world.disks[2], DROP_SET, cstr("old")));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], DROP_COPIES, cstr("sessions/3/old~1")));
    tailcopy_kit_cut(&world, 1u, 3u, false);
    tailcopy_connected(&world.copies[0], 3u);
    tailcopy_connected(&world.copies[2], 1u);
    tailcopy_kit_pass(&world, 3000u);
    CHECK(test, !tailcopy_kit_has(&world.disks[2], DROP_SET, cstr("old")));
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
}

static void t_a_file_without_a_drop_is_never_deleted(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("stay"), (tailcopy_kit_blob){"ok\n", 3u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("stay")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK(test, tailcopy_kit_erase(&world.disks[0], DROP_SET, cstr("stay")));
    tailcopy_kit_jump(&world, 24u * DROP_HOUR);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], DROP_COPIES, cstr("sessions/1/stay~1"), (tailcopy_kit_blob){"ok\n", 3u}));
}

static void t_the_number_of_open_drops_is_right_after_a_start(ctest_t *test) {
    tailcopy_pair p12 = {.from = 1u, .into = 2u};
    tailcopy_pair p13 = {.from = 1u, .into = 3u};
    tailcopy_pair p11 = {.from = 1u, .into = 1u};
    tailcopy_kit_reset(&world, DROP_MASK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/o1"), world.now_ms), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/o2"), world.now_ms), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/o3"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 200u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p12), 3u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 3u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p11), 0u);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p12), 3u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 3u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p11), 0u);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_pass(&world, 2000u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p12), 0u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 3u);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p12), 0u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 3u);
}

static void t_a_drop_that_waits_is_said_once(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_MASK);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/wait"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 60000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 3u, TAILCOPY_SAYS_DROP_WAITS), 1u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    tailcopy_machines(&world.copies[0], DROP_TWO);
    tailcopy_kit_pass(&world, 200u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
}

static uint32_t third_told;

static void count_third(uint32_t from, uint32_t into, const listframe *frame) {
    if (from == 1u && into == 3u && frame->kind == LISTFRAME_TAIL_DROP) third_told++;
}

static const tailcopy_kit_send_ops count_third_ops = {count_third};

static void t_a_machine_off_the_list_at_a_start_is_not_waited_for(ctest_t *test) {
    tailcopy_pair p12 = {.from = 1u, .into = 2u};
    tailcopy_pair p13 = {.from = 1u, .into = 3u};
    tailcopy_kit_reset(&world, DROP_MASK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/w"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2000u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 1u);
    world.peers[0] = DROP_TWO;
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p12), 1u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 0u);
    third_told = 0;
    world.on_send = &count_third_ops;
    world.cut[3][1] = true;
    tailcopy_connected(&world.copies[0], 3u);
    tailcopy_kit_pass(&world, 15000u);
    CHECK_EQ_U64(test, third_told, 1u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 2u, TAILCOPY_SAYS_DROP_WAITS), 1u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 3u, TAILCOPY_SAYS_DROP_WAITS), 0u);
    tailcopy_machines(&world.copies[0], DROP_MASK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 1u);
    tailcopy_machines(&world.copies[0], DROP_TWO);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 0u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_pass(&world, 1000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
}

static void t_an_ended_drop_is_not_counted_again(ctest_t *test) {
    tailcopy_pair p13 = {.from = 1u, .into = 3u};
    tailcopy_kit_reset(&world, DROP_MASK);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/w"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2000u);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 1u);
    tailcopy_machines(&world.copies[0], DROP_TWO);
    tailcopy_kit_pass(&world, 1000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    tailcopy_machines(&world.copies[0], DROP_MASK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 0u);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_U64(test, tailcopy_open_drops(&world.copies[0], 0u, &p13), 0u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/w"), world.now_ms), TAILCOPY_DROPPED);
}

static void t_a_book_error_does_not_keep_a_machine_on_the_list(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_MASK);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/w"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    CHECK(test, simfs_fault(&world.books[0], &(simfs_fault_t){.kind = SIMFS_FAULT_FSYNC_IO, .arg = 1u}));
    tailcopy_machines(&world.copies[0], DROP_TWO);
    tailcopy_kit_pass(&world, 1000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 0u);
    tailcopy_kit_pass(&world, 5000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
}

static void t_a_drop_said_twice(ctest_t *test) {
    char name[32];
    tailcopy_kit_reset(&world, DROP_TWO);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/x0"), world.now_ms), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/x0"), world.now_ms), TAILCOPY_OK);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    tailcopy_kit_pass(&world, 500u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/x0"), world.now_ms), TAILCOPY_DROPPED);
    for (uint32_t idx = 1u; idx < TAILCOPY_DROPS; idx++) {
        int len = snprintf(name, sizeof name, "sessions/1/x%u", idx);
        CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], (core_str_t){name, (size_t)len}, world.now_ms), TAILCOPY_OK);
    }
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/full"), world.now_ms), TAILCOPY_FULL);
    tailcopy_kit_jump(&world, DROP_HOUR);
    tailcopy_kit_pass(&world, 200u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/full"), world.now_ms), TAILCOPY_OK);
}

static void t_a_link_is_left_alone(ctest_t *test) {
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    CHECK(test, tailcopy_kit_put(&world.disks[0], DROP_SET, cstr("lnk"), (tailcopy_kit_blob){"x", 1u}));
    world.disks[0].files[0].plain = false;
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("run/talk~2/x")), TAILCOPY_ARGUMENT);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("run/talk~2")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("lnk")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1500u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/lnk"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 500u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    CHECK(test, tailcopy_kit_has(&world.disks[0], DROP_SET, cstr("lnk")));
}

static void t_unsent_replies_are_counted(ctest_t *test) {
    static listframe drop_it;
    static listframe tail;
    drop_it = (listframe){.kind = LISTFRAME_TAIL_DROP, .name = cstr("sessions/1/u"),
                          .body = {.tail_drop = {.generation = 1u, .step = LISTFRAME_DROP_IT}}};
    tail = (listframe){.kind = LISTFRAME_TAIL, .name = cstr("sessions/1/u"),
                       .body = {.tail = {.generation = 1u}}};
    tailcopy_kit_reset(&world, DROP_TWO);
    tailcopy_kit_connect_all(&world);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/u"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1000u);
    world.copies[0].unsent = 0u;
    tailcopy_lost(&world.copies[0], 2u);
    tailcopy_frame(&world.copies[0], 2u, &drop_it, world.now_ms);
    tailcopy_frame(&world.copies[0], 2u, &tail, world.now_ms);
    CHECK_EQ_U64(test, world.copies[0].unsent, 1u);
    tailcopy_lost(&world.copies[1], 1u);
    world.copies[1].unsent = 0u;
    tailcopy_frame(&world.copies[1], 1u, &drop_it, world.now_ms);
    tailcopy_frame(&world.copies[1], 1u, &tail, world.now_ms);
    CHECK_EQ_U64(test, world.copies[1].unsent, 2u);
}

CTEST_SUITE("tailcopy_drop",
            {"unsent_replies_are_counted", t_unsent_replies_are_counted},
            {"r16_a_dropped_file_does_not_come_back", t_r16_a_dropped_file_does_not_come_back},
            {"r16_origin_on_peer_returns_and_drops", t_r16_origin_on_peer_returns_and_drops},
            {"open_drops_are_said_before_the_first_tail", t_open_drops_are_said_before_the_first_tail},
            {"a_note_kept_longer_elsewhere_deletes_nothing", t_a_note_kept_longer_elsewhere_deletes_nothing},
            {"a_late_frame_makes_no_new_file", t_a_late_frame_makes_no_new_file},
            {"a_name_is_free_after_an_hour", t_a_name_is_free_after_an_hour},
            {"an_earlier_place_is_told_too", t_an_earlier_place_is_told_too},
            {"the_note_of_others_lives_as_long_as_the_drop", t_the_note_of_others_lives_as_long_as_the_drop},
            {"a_file_without_a_drop_is_never_deleted", t_a_file_without_a_drop_is_never_deleted},
            {"the_number_of_open_drops_is_right_after_a_start", t_the_number_of_open_drops_is_right_after_a_start},
            {"a_drop_that_waits_is_said_once", t_a_drop_that_waits_is_said_once},
            {"a_machine_off_the_list_at_a_start_is_not_waited_for", t_a_machine_off_the_list_at_a_start_is_not_waited_for},
            {"an_ended_drop_is_not_counted_again", t_an_ended_drop_is_not_counted_again},
            {"a_book_error_does_not_keep_a_machine_on_the_list", t_a_book_error_does_not_keep_a_machine_on_the_list},
            {"a_drop_said_twice", t_a_drop_said_twice},
            {"a_link_is_left_alone", t_a_link_is_left_alone})
