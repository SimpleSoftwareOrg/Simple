#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/tailcopy/tests/tailcopy_kit.h"

enum {
    LIMIT_SET = TAILCOPY_KIT_SET_BASE,
    LIMIT_MASK = (1u << 1) | (1u << 2),
    LIMIT_SIZE = 1048576,
    LIMIT_EXPECT_TURN = 838656,
    LIMIT_REPLIES = 512
};

typedef struct limit_reply_item {
    char name[TAILCOPY_NAME_MOST];
    uint32_t length;
    listframe_tail_at body;
} limit_reply_item;

static tailcopy_kit_world world;
static uint64_t got_bytes[TAILCOPY_FILES];
static uint32_t got_pieces[TAILCOPY_FILES];
static uint64_t turn_bytes;
static bool order_bad;
static bool answer_fits;
static limit_reply_item replies[LIMIT_REPLIES];
static uint32_t reply_count;
static listframe limit_frame;
static tailcopy_state limit_state;

static uint32_t parse_idx(core_str_t name) {
    uint32_t val = 0;
    for (size_t pos = 12u; pos < name.len; pos++) {
        val = val * 10u + (uint32_t)(name.ptr[pos] - '0');
    }
    return val;
}

static void queue_reply(core_str_t name, uint32_t gen, uint64_t begin, listframe_tail_answer kind) {
    limit_reply_item *item;
    if (reply_count >= LIMIT_REPLIES) return;
    item = &replies[reply_count++];
    memcpy(item->name, name.ptr, name.len);
    item->length = name.len & UINT32_MAX;
    item->body = (listframe_tail_at){.generation = gen, .begin = begin, .answer = kind & UINT16_MAX};
}

static void flush_replies(void) {
    for (uint32_t idx = 0; idx < reply_count; idx++) {
        memset(&limit_frame, 0, sizeof limit_frame);
        limit_frame.kind = LISTFRAME_TAIL_AT;
        limit_frame.name = (core_str_t){replies[idx].name, replies[idx].length};
        limit_frame.body.tail_at = replies[idx].body;
        tailcopy_frame(&world.copies[0], 2u, &limit_frame, world.now_ms);
    }
    reply_count = 0;
}

static void limit_on_send(uint32_t from, uint32_t into, const listframe *frame) {
    uint32_t idx;
    if (from != 1u || into != 2u || frame->kind != LISTFRAME_TAIL) return;
    idx = parse_idx(frame->name);
    if (frame->body.tail.last == 1u) {
        if (frame->body.tail.whole > 0u) {
            queue_reply(frame->name, 1u, frame->body.tail.whole, LISTFRAME_TAIL_FITS);
        } else {
            queue_reply(frame->name, 1u, 0u, LISTFRAME_TAIL_BEHIND);
        }
        return;
    }
    if (frame->body.tail.begin != got_bytes[idx]) order_bad = true;
    got_bytes[idx] += frame->count;
    got_pieces[idx]++;
    turn_bytes += frame->count;
    if (answer_fits) {
        queue_reply(frame->name, 1u, got_bytes[idx], LISTFRAME_TAIL_FITS);
    }
}

static const tailcopy_kit_send_ops limit_on_send_ops = {limit_on_send};

static void step_limit_turn(void) {
    (void)tailcopy_turn(&world.copies[0], world.now_ms, 1000u);
    flush_replies();
    world.now_ms += 100u;
}

__attribute__((noinline)) static void setup_128(uint64_t size) {
    tailcopy_kit_reset(&world, LIMIT_MASK);
    memset(got_bytes, 0, sizeof got_bytes);
    memset(got_pieces, 0, sizeof got_pieces);
    reply_count = 0;
    order_bad = false;
    answer_fits = true;
    world.custom_send[1] = true;
    world.on_send = &limit_on_send_ops;
    tailcopy_connected(&world.copies[0], 2u);
    (void)tailcopy_into(&world.copies[0], 2u);
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        char path[16];
        int len = snprintf(path, sizeof path, "f%03u", idx);
        (void)tailcopy_kit_put_pat(&world.disks[0], LIMIT_SET, (core_str_t){path, (size_t)len}, size);
        (void)tailcopy_follow(&world.copies[0], 0u, (core_str_t){path, (size_t)len});
    }
}

static void t_the_limit_holds_with_128_files(ctest_t *test) {
    uint64_t ten = 0;
    setup_128(LIMIT_SIZE);
    step_limit_turn();
    for (uint32_t turn = 0; turn < 10u; turn++) {
        turn_bytes = 0;
        step_limit_turn();
        CHECK_EQ_U64(test, turn_bytes, LIMIT_EXPECT_TURN);
        ten += turn_bytes;
    }
    CHECK_EQ_U64(test, ten, LIMIT_EXPECT_TURN * 10u);
    for (uint32_t turn = 0; turn < 190u; turn++) step_limit_turn();
    CHECK(test, !order_bad);
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        CHECK_EQ_U64(test, got_bytes[idx], LIMIT_SIZE);
    }
}

static void t_every_file_gets_its_turn(ctest_t *test) {
    uint32_t two = 0;
    uint32_t one = 0;
    setup_128(LIMIT_SIZE);
    step_limit_turn();
    step_limit_turn();
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (got_pieces[idx] == 2u) two++;
        if (got_pieces[idx] == 1u) one++;
    }
    CHECK_EQ_U64(test, two, 106u);
    CHECK_EQ_U64(test, one, 22u);
}

static void t_late_is_said_once(ctest_t *test) {
    tailcopy_kit_reset(&world, LIMIT_MASK);
    memset(got_bytes, 0, sizeof got_bytes);
    memset(got_pieces, 0, sizeof got_pieces);
    reply_count = 0;
    world.custom_send[1] = true;
    world.on_send = &limit_on_send_ops;
    answer_fits = false;
    tailcopy_connected(&world.copies[0], 2u);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], LIMIT_SET, core_str_from_cstr("f000"), 100u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("f000")), TAILCOPY_OK);
    for (uint32_t turn = 0; turn < 101u; turn++) step_limit_turn();
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), 0u);
    step_limit_turn();
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), 1u);
    for (uint32_t turn = 0; turn < 600u; turn++) step_limit_turn();
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), 1u);
    queue_reply(core_str_from_cstr("sessions/1/f000"), 1u, 100u, LISTFRAME_TAIL_FITS);
    flush_replies();
    step_limit_turn();
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_IN_TIME), 1u);
}

static void setup_late(ctest_t *test, uint64_t before_cut_ms, uint64_t after_cut_ms) {
    tailcopy_kit_reset(&world, LIMIT_MASK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], LIMIT_SET, core_str_from_cstr("late"), 5000u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("late")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, before_cut_ms);
    tailcopy_kit_cut(&world, 1u, 2u, true);
    tailcopy_kit_pass(&world, after_cut_ms);
}

static void check_in_time(ctest_t *test, uint32_t times, uint64_t safe) {
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], core_str_from_cstr("sessions/1/late"), &limit_state), TAILCOPY_OK);
    CHECK_EQ_U64(test, limit_state.safe, safe);
    CHECK(test, !limit_state.late);
    CHECK_EQ_U64(test, tailcopy_behind(&world.copies[0], 0u), 0u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), times);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_IN_TIME), times);
}

static void t_a_shorter_file_is_not_late(ctest_t *test) {
    setup_late(test, 500u, 0u);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    CHECK(test, tailcopy_kit_cut_file(&world.disks[0], LIMIT_SET, core_str_from_cstr("late"), 100u));
    tailcopy_kit_pass(&world, 60000u);
    check_in_time(test, 0u, 100u);
}

static void t_a_late_file_cut_to_nothing_is_in_time(ctest_t *test) {
    setup_late(test, 0u, 12000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), 1u);
    CHECK(test, tailcopy_kit_cut_file(&world.disks[0], LIMIT_SET, core_str_from_cstr("late"), 0u));
    tailcopy_kit_pass(&world, 1500u);
    check_in_time(test, 1u, 0u);
}

static void t_a_late_file_that_is_closed_is_in_time(ctest_t *test) {
    setup_late(test, 500u, 12000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_LATE), 1u);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], core_str_from_cstr("sessions/1/late")), TAILCOPY_OK);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    tailcopy_kit_connect_all(&world);
    tailcopy_kit_pass(&world, 3000u);
    check_in_time(test, 1u, 5000u);
    CHECK_EQ_I64(test, limit_state.step, TAILCOPY_DONE);
}

static void t_a_place_gets_free_again(ctest_t *test) {
    setup_128(3584u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], LIMIT_SET, core_str_from_cstr("f128"), 3584u));
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], LIMIT_SET, core_str_from_cstr("f129"), 3584u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("f128")), TAILCOPY_FULL);
    step_limit_turn();
    step_limit_turn();
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], core_str_from_cstr("sessions/1/f000")), TAILCOPY_OK);
    for (uint32_t turn = 0; turn < 5u; turn++) step_limit_turn();
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_CLOSED), 1u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("f128")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], core_str_from_cstr("sessions/1/f000"), &limit_state), TAILCOPY_NO_SUCH);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("f129")), TAILCOPY_FULL);
    CHECK_EQ_I64(test, tailcopy_leave(&world.copies[0], core_str_from_cstr("sessions/1/f003")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, core_str_from_cstr("f129")), TAILCOPY_OK);
    CHECK_EQ_U64(test, world.drop_seen, 0u);
}

CTEST_SUITE("tailcopy_limit",
            {"the_limit_holds_with_128_files", t_the_limit_holds_with_128_files},
            {"every_file_gets_its_turn", t_every_file_gets_its_turn},
            {"late_is_said_once", t_late_is_said_once},
            {"a_shorter_file_is_not_late", t_a_shorter_file_is_not_late},
            {"a_late_file_cut_to_nothing_is_in_time", t_a_late_file_cut_to_nothing_is_in_time},
            {"a_late_file_that_is_closed_is_in_time", t_a_late_file_that_is_closed_is_in_time},
            {"a_place_gets_free_again", t_a_place_gets_free_again})
