#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/tailcopy/tests/tailcopy_kit.h"

enum {
    TEST_SET = TAILCOPY_KIT_SET_BASE,
    TEST_COPIES = TAILCOPY_KIT_COPIES,
    TEST_MASK = (1u << 1) | (1u << 2) | (1u << 3)
};

static tailcopy_kit_world world;
static unsigned char buf_one[70000];
static unsigned char buf_two[70000];
static unsigned char raw_frame[LISTFRAME_MOST_BYTES];
static listframe test_frame;

static core_str_t cstr(const char *text) {
    return core_str_from_cstr(text);
}

static void fill_pat(unsigned char *out, uint64_t len, uint32_t salt) {
    for (uint64_t idx = 0; idx < len; idx++) {
        out[idx] = (unsigned char)((idx + salt) % 251u);
    }
}

static void setup_pair(uint32_t target) {
    tailcopy_kit_reset(&world, TEST_MASK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], target);
}

static void t_new_bytes_are_there_within_three_seconds(ctest_t *test) {
    uint32_t targets[2] = {2u, 1u};
    for (uint32_t mode = 0; mode < 2u; mode++) {
        uint32_t dst = targets[mode] - 1u;
        setup_pair(targets[mode]);
        CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("log"), (tailcopy_kit_blob){"", 0u}));
        CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("log")), TAILCOPY_OK);
        tailcopy_kit_pass(&world, 1000u);
        for (uint32_t step = 0; step < 10u; step++) {
            uint64_t len = (step + 1u) * 4u;
            fill_pat(buf_one, len, 0u);
            tailcopy_kit_pass(&world, step * 100u);
            CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("log"), (tailcopy_kit_blob){buf_one, len}));
            tailcopy_kit_pass(&world, 2100u - step * 100u);
            CHECK(test, tailcopy_kit_equal(&world.disks[dst], TEST_COPIES, cstr("sessions/1/log~1"), (tailcopy_kit_blob){buf_one, len}));
            CHECK(test, !world.judge_bad && !world.write_bad);
        }
    }
}

static void t_nothing_is_told_before_the_sync(ctest_t *test) {
    tailcopy_state state;
    uint8_t want[32] = {0x69, 0xdb, 0xee, 0x89, 0x39, 0x09, 0xfa, 0x17, 0xd1, 0xbe, 0x39, 0x7e, 0x0c, 0x07, 0x69, 0x13,
                        0x36, 0xfe, 0x42, 0x04, 0x9c, 0x29, 0xd4, 0x03, 0x46, 0x7d, 0x3d, 0x4a, 0x1f, 0xc3, 0xb5, 0xa1};
    uint8_t zeros[32] = {0};
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], TEST_SET, cstr("p"), 5000u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("p")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 600u);
    CHECK_EQ_U64(test, tailcopy_behind(&world.copies[0], 0u), 5000u);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/p"), &state), TAILCOPY_OK);
    CHECK_EQ_U64(test, state.safe, 0u);
    CHECK_EQ_I64(test, state.step, TAILCOPY_GROWS);
    CHECK(test, memcmp(state.digest, zeros, 32u) == 0);
    tailcopy_kit_pass(&world, 600u);
    CHECK_EQ_U64(test, tailcopy_behind(&world.copies[0], 0u), 0u);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/p"), &state), TAILCOPY_OK);
    CHECK_EQ_U64(test, state.safe, 5000u);
    CHECK(test, memcmp(state.digest, zeros, 32u) == 0);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/p")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 1000u);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/p"), &state), TAILCOPY_OK);
    CHECK_EQ_I64(test, state.step, TAILCOPY_DONE);
    CHECK(test, memcmp(state.digest, want, 32u) == 0);
}

static void cut_on_gen2(uint32_t from, uint32_t into, const listframe *frame) {
    if (from == 1u && into == 2u && frame->kind == LISTFRAME_TAIL && frame->body.tail.generation == 2u) {
        tailcopy_kit_cut(&world, 1u, 2u, true);
        world.on_send = NULL;
    }
}

static const tailcopy_kit_send_ops cut_on_gen2_ops = {cut_on_gen2};

static void t_a_replaced_file_is_copied_anew(ctest_t *test) {
    tailcopy_reading reading = {0};
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 1u);
    fill_pat(buf_two, 6000u, 7u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("r"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("r")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/r~1"), (tailcopy_kit_blob){buf_one, 5000u}));
    world.on_send = &cut_on_gen2_ops;
    CHECK(test, tailcopy_kit_replace(&world.disks[0], TEST_SET, cstr("r"), (tailcopy_kit_blob){buf_two, 6000u}));
    tailcopy_kit_pass(&world, 1500u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/r"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.generation, 1u);
    CHECK_EQ_U64(test, reading.bytes, 5000u);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    tailcopy_kit_pass(&world, 8000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/r~2"), (tailcopy_kit_blob){buf_two, 6000u}));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], TEST_COPIES, cstr("sessions/1/r~1")));
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_ANEW), 1u);
}

static void t_a_shorter_file_is_copied_anew(ctest_t *test) {
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("s"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("s")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK(test, tailcopy_kit_cut_file(&world.disks[0], TEST_SET, cstr("s"), 100u));
    tailcopy_kit_pass(&world, 3000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/s~2"), (tailcopy_kit_blob){buf_one, 100u}));
    CHECK(test, tailcopy_kit_has(&world.disks[1], TEST_COPIES, cstr("sessions/1/s~1")));
}

static void t_a_half_line_is_not_offered_to_a_reader(ctest_t *test) {
    tailcopy_reading reading = {0};
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("a"), (tailcopy_kit_blob){"one\ntwo\nthr", 11u}));
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("b"), (tailcopy_kit_blob){"abc", 3u}));
    memset(buf_one, 'x', 70000u);
    buf_one[3] = '\n';
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("c"), (tailcopy_kit_blob){buf_one, 70000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("a")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("b")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("c")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/a"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.whole, 8u);
    CHECK_EQ_U64(test, reading.bytes, 11u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/b"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.whole, 0u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/c"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.whole, 4u);
    CHECK_EQ_U64(test, reading.bytes, 70000u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("a"), (tailcopy_kit_blob){"one\ntwo\nthree\n", 14u}));
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/a"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.whole, 14u);
}

static uint64_t link_arrived;
static uint32_t link_early;
static uint32_t link_tries;
static bool link_twice;
static bool link_was_cut;

static void watch_piece(uint64_t begin, uint32_t count) {
    if (link_was_cut && begin < 20000u) link_early++;
    if (link_was_cut && begin == 20000u) link_tries++;
    if (world.cut[1][2]) return;
    if (begin < link_arrived) link_twice = true;
    link_arrived = begin + count;
}

static void watch_link(uint32_t from, uint32_t into, const listframe *frame) {
    if (from != 1u || into != 2u || frame->kind != LISTFRAME_TAIL || frame->body.tail.last != 0u) return;
    watch_piece(frame->body.tail.begin, frame->count);
}

static const tailcopy_kit_send_ops watch_link_ops = {watch_link};

static void cut_and_heal(ctest_t *test, bool connects) {
    setup_pair(2u);
    link_arrived = 0;
    link_early = 0;
    link_tries = 0;
    link_twice = false;
    link_was_cut = false;
    world.on_send = &watch_link_ops;
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("link"), (tailcopy_kit_blob){buf_one, 20000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("link")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_U64(test, link_arrived, 20000u);
    tailcopy_kit_cut(&world, 1u, 2u, true);
    link_was_cut = true;
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("link"), (tailcopy_kit_blob){buf_one, 30000u}));
    tailcopy_kit_pass(&world, 7000u);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    if (connects) tailcopy_kit_connect_all(&world);
    tailcopy_kit_pass(&world, connects ? 3000u : 8000u);
}

static void t_a_cut_link_goes_on_where_it_was(ctest_t *test) {
    fill_pat(buf_one, 30000u, 3u);
    for (uint32_t round = 0; round < 2u; round++) {
        cut_and_heal(test, round == 1u);
        CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/link~1"), (tailcopy_kit_blob){buf_one, 30000u}));
        CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_ANEW), 0u);
        CHECK_EQ_U64(test, link_early, 0u);
        CHECK(test, link_tries >= 1u && link_tries <= 3u);
        CHECK(test, !link_twice);
        CHECK(test, !world.judge_bad && !world.write_bad);
    }
}

static void t_a_start_goes_on_where_it_was(ctest_t *test) {
    uint32_t before;
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 4u);
    fill_pat(buf_two, 6000u, 9u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("k"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("k")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("k")), TAILCOPY_OK);
    before = world.sent_total;
    tailcopy_kit_pass(&world, 1500u);
    CHECK(test, world.sent_total - before <= 6u);
    CHECK(test, tailcopy_kit_replace(&world.disks[0], TEST_SET, cstr("k"), (tailcopy_kit_blob){buf_two, 6000u}));
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("k")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 3000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/k~2"), (tailcopy_kit_blob){buf_two, 6000u}));
}

static void t_unsynced_bytes_are_synced_after_a_start(ctest_t *test) {
    tailcopy_state state = {0};
    tailcopy_reading reading = {0};
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], TEST_SET, cstr("u"), 5000u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("u")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 500u);
    CHECK(test, tailcopy_kit_equal_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/u~1"), 5000u));
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
    tailcopy_kit_connect_all(&world);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/u")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 5000u);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/u"), &state), TAILCOPY_OK);
    CHECK_EQ_I64(test, state.step, TAILCOPY_DONE);
    CHECK(test, !world.judge_bad);
    tailcopy_kit_revive(&world.disks[1]);
    CHECK(test, tailcopy_kit_equal_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/u~1"), 5000u));
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/u"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.bytes, 5000u);
}

static uint32_t append_calls;

static int64_t third_append(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    append_calls++;
    return append_calls == 3u ? -ENOSPC : tailcopy_kit_sys.append(context, spot, piece);
}

static void t_an_append_error_tells_nothing_unsynced(ctest_t *test) {
    static tailcopy_sys full_sys;
    setup_pair(2u);
    append_calls = 0;
    full_sys = tailcopy_kit_sys;
    full_sys.append = third_append;
    world.copies[1].config.sys = &full_sys;
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], TEST_SET, cstr("e"), 10000u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("e")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 15000u);
    CHECK(test, append_calls > 3u);
    CHECK(test, !world.judge_bad);
    tailcopy_kit_revive(&world.disks[1]);
    CHECK(test, tailcopy_kit_equal_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/e~1"), 10000u));
}

static void t_a_cut_during_hashes_does_not_hang(ctest_t *test) {
    tailcopy_state state;
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], TEST_SET, cstr("h"), 5000000u));
    CHECK(test, tailcopy_kit_put_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/h~1"), 5000000u));
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("h")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 200u);
    CHECK(test, world.copies[0].own_hash.runs);
    CHECK(test, tailcopy_kit_cut_file(&world.disks[0], TEST_SET, cstr("h"), 100u));
    tailcopy_kit_pass(&world, 4000u);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/h"), &state), TAILCOPY_OK);
    CHECK(test, !world.copies[0].own_hash.runs);
    CHECK(test, tailcopy_kit_equal_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/h~2"), 100u));
}

static void t_a_remove_during_copy_hash_does_not_hang(ctest_t *test) {
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[0], TEST_SET, cstr("ch"), 6000000u));
    CHECK(test, tailcopy_kit_put_pat(&world.disks[1], TEST_COPIES, cstr("sessions/1/ch~1"), 6000000u));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("ch")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/ch")), TAILCOPY_OK);
    while (!world.copies[1].copy_hash.runs) tailcopy_kit_pass(&world, 100u);
    CHECK(test, world.copies[1].copy_hash.runs);
    CHECK(test, tailcopy_kit_erase(&world.disks[1], TEST_COPIES, cstr("sessions/1/ch~1")));
    tailcopy_kit_pass(&world, 100u);
    CHECK(test, !world.copies[1].copy_hash.runs);
}

static void t_unsynced_bytes_are_not_offered_after_replacement(ctest_t *test) {
    tailcopy_reading reading = {0};
    setup_pair(2u);
    fill_pat(buf_one, 3584u, 2u);
    test_frame = (listframe){.kind = LISTFRAME_TAIL, .name = cstr("sessions/1/u"), .bytes = buf_one, .count = 3584u,
                             .body = {.tail = {.generation = 1u, .whole = 3584u}}};
    tailcopy_frame(&world.copies[1], 1u, &test_frame, 1000u);
    test_frame.count = 100u;
    test_frame.body.tail.generation = 2u;
    test_frame.body.tail.whole = 100u;
    tailcopy_frame(&world.copies[1], 1u, &test_frame, 1100u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/u"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.bytes, 0u);
    CHECK_EQ_U64(test, reading.whole, 0u);
}

static int64_t bad_read(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    if (core_str_eq(spot->path, cstr("bad"))) return -EACCES;
    return tailcopy_kit_sys.read(context, spot, piece);
}

static tailcopy_sys err_sys;

static void t_a_read_error_does_not_starve_other_files(ctest_t *test) {
    setup_pair(2u);
    err_sys = tailcopy_kit_sys;
    err_sys.read = bad_read;
    world.copies[0].config.sys = &err_sys;
    fill_pat(buf_one, 5000u, 3u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("bad"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("good"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("bad")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("good")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 4000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/good~1"), (tailcopy_kit_blob){buf_one, 5000u}));
}

static void t_differs_at_max_gen_keeps_file_name(ctest_t *test) {
    setup_pair(2u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("z"), (tailcopy_kit_blob){"hi\n", 3u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("z")), TAILCOPY_OK);
    world.copies[0].files[0].generation = UINT32_MAX;
    world.copies[0].files[0].step = TAILCOPY_CHECKS;
    world.copies[0].files[0].closing = true;
    test_frame = (listframe){.kind = LISTFRAME_TAIL_AT, .name = cstr("sessions/1/z"),
                             .body = {.tail_at = {.generation = UINT32_MAX, .answer = LISTFRAME_TAIL_DIFFERS}}};
    tailcopy_frame(&world.copies[0], 2u, &test_frame, world.now_ms);
    CHECK_EQ_U64(test, world.told_count, 1u);
    CHECK_EQ_I64(test, world.told[0].what, TAILCOPY_SAYS_DIFFERS);
    CHECK(test, memcmp(world.told[0].name, "sessions/1/z", 12u) == 0);
}

static void t_a_closed_file_with_a_changed_byte_is_noticed(ctest_t *test) {
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 5u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("f"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("f")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    world.disks[1].data[0][7] ^= 1u;
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/f")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 5000u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DIFFERS), 1u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_CLOSED), 1u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/f~2"), (tailcopy_kit_blob){buf_one, 5000u}));
}

static void t_a_check_waits_for_its_own_answer(ctest_t *test) {
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 6u);
    CHECK(test, tailcopy_kit_put_pat(&world.disks[2], TEST_SET, cstr("big"), 62914560u));
    CHECK(test, tailcopy_kit_put_pat(&world.disks[1], TEST_COPIES, cstr("sessions/3/big~1"), 62914560u));
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("m"), (tailcopy_kit_blob){buf_one, 4900u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("m")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    world.disks[1].data[0][7] ^= 1u;
    (void)tailcopy_into(&world.copies[2], 2u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[2], 0u, cstr("big")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[2], cstr("sessions/3/big")), TAILCOPY_OK);
    while (!world.copies[1].copy_hash.runs) tailcopy_kit_pass(&world, 100u);
    world.keep_kind = LISTFRAME_TAIL;
    world.keep_from = 1u;
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("m"), (tailcopy_kit_blob){buf_one, 5000u}));
    tailcopy_kit_pass(&world, 1000u);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_connected(&world.copies[1], 1u);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/m")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 200u);
    tailcopy_kit_replay(&world);
    tailcopy_kit_pass(&world, 8000u);
    CHECK(test, !world.judge_bad);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DIFFERS), 1u);
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_CLOSED), 1u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/m~2"), (tailcopy_kit_blob){buf_one, 5000u}));
}

static void t_a_strange_generation_ends_in_a_new_copy(ctest_t *test) {
    uint32_t raw_len = 0;
    unsigned char byte_z = 'z';
    test_frame = (listframe){.kind = LISTFRAME_TAIL,
                             .name = cstr("sessions/1/g"),
                             .bytes = &byte_z,
                             .count = 1u,
                             .body = {.tail = {.generation = 2u, .whole = 1u}}};
    setup_pair(2u);
    fill_pat(buf_one, 5000u, 8u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("g"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("g")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, listframe_write(raw_frame, &raw_len, &test_frame), LISTFRAME_OK);
    CHECK_EQ_I64(test, listframe_read(raw_frame, raw_len, &test_frame), LISTFRAME_OK);
    tailcopy_frame(&world.copies[1], 1u, &test_frame, world.now_ms);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_kit_pass(&world, 5000u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/g~3"), (tailcopy_kit_blob){buf_one, 5000u}));
    CHECK(test, !tailcopy_kit_has(&world.disks[1], TEST_COPIES, cstr("sessions/1/g~2")));
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_ANEW), 1u);
}

static void t_one_machine_uses_a_second_folder(ctest_t *test) {
    tailcopy_reading reading = {0};
    setup_pair(1u);
    world.peers[0] = 1u << 1;
    tailcopy_machines(&world.copies[0], 1u << 1);
    fill_pat(buf_one, 40u, 3u);
    CHECK_EQ_I64(test, tailcopy_place(&world.copies[0]), TAILCOPY_OTHER_DISK);
    world.disks[0].copies_dev = world.disks[0].folder_dev;
    CHECK_EQ_I64(test, tailcopy_into(&world.copies[0], 1u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_place(&world.copies[0]), TAILCOPY_FOLDER);
    world.disks[0].copies_dev = 2u;
    world.one_disk[0] = true;
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_into(&world.copies[0], 1u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_place(&world.copies[0]), TAILCOPY_FOLDER);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("local"), (tailcopy_kit_blob){buf_one, 40u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("local")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 2500u);
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[0], cstr("sessions/1/local"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.bytes, 40u);
    CHECK_EQ_I64(test, tailcopy_drop(&world.copies[0], cstr("sessions/1/local"), world.now_ms), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 100u);
    CHECK(test, !tailcopy_kit_has(&world.disks[0], TEST_SET, cstr("local")));
    CHECK(test, !tailcopy_kit_has(&world.disks[0], TEST_COPIES, cstr("sessions/1/local~1")));
    CHECK_EQ_U64(test, tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED), 1u);
    CHECK_EQ_U64(test, world.sent_total, 0u);
}

static void t_a_folder_in_the_followed_one_is_refused(ctest_t *test) {
    tailcopy_kit_reset(&world, TEST_MASK);
    world.disks[0].inside_ab = 1;
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_FOLDER_INSIDE);
    world.disks[0].inside_ab = 0;
    world.disks[0].inside_ba = 1;
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_FOLDER_INSIDE);
}

static void t_a_second_machine_joins(ctest_t *test) {
    tailcopy_state state;
    setup_pair(1u);
    fill_pat(buf_one, 20000u, 11u);
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("live"), (tailcopy_kit_blob){buf_one, 20000u}));
    CHECK(test, tailcopy_kit_put(&world.disks[0], TEST_SET, cstr("done"), (tailcopy_kit_blob){buf_one, 20000u}));
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("live")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("done")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_close(&world.copies[0], cstr("sessions/1/done")), TAILCOPY_OK);
    tailcopy_kit_pass(&world, 3000u);
    tailcopy_lost(&world.copies[0], 2u);
    CHECK_EQ_I64(test, tailcopy_into(&world.copies[0], 2u), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("done")), TAILCOPY_OK);
    CHECK_EQ_I64(test, tailcopy_state_of(&world.copies[0], cstr("sessions/1/done"), &state), TAILCOPY_OK);
    CHECK_EQ_U64(test, state.safe, 0u);
    CHECK_EQ_U64(test, tailcopy_behind(&world.copies[0], 0u), 40000u);
    tailcopy_connected(&world.copies[0], 2u);
    tailcopy_kit_pass(&world, 3500u);
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/live~1"), (tailcopy_kit_blob){buf_one, 20000u}));
    CHECK(test, tailcopy_kit_equal(&world.disks[1], TEST_COPIES, cstr("sessions/1/done~1"), (tailcopy_kit_blob){buf_one, 20000u}));
    CHECK(test, tailcopy_kit_has(&world.disks[0], TEST_COPIES, cstr("sessions/1/live~1")));
}

CTEST_SUITE("tailcopy_follow",
            {"new_bytes_are_there_within_three_seconds", t_new_bytes_are_there_within_three_seconds},
            {"nothing_is_told_before_the_sync", t_nothing_is_told_before_the_sync},
            {"a_replaced_file_is_copied_anew", t_a_replaced_file_is_copied_anew},
            {"a_shorter_file_is_copied_anew", t_a_shorter_file_is_copied_anew},
            {"a_half_line_is_not_offered_to_a_reader", t_a_half_line_is_not_offered_to_a_reader},
            {"a_cut_link_goes_on_where_it_was", t_a_cut_link_goes_on_where_it_was},
            {"a_start_goes_on_where_it_was", t_a_start_goes_on_where_it_was},
            {"unsynced_bytes_are_synced_after_a_start", t_unsynced_bytes_are_synced_after_a_start},
            {"an_append_error_tells_nothing_unsynced", t_an_append_error_tells_nothing_unsynced},
            {"a_cut_during_hashes_does_not_hang", t_a_cut_during_hashes_does_not_hang},
            {"a_remove_during_copy_hash_does_not_hang", t_a_remove_during_copy_hash_does_not_hang},
            {"unsynced_bytes_are_not_offered_after_replacement", t_unsynced_bytes_are_not_offered_after_replacement},
            {"a_read_error_does_not_starve_other_files", t_a_read_error_does_not_starve_other_files},
            {"differs_at_max_gen_keeps_file_name", t_differs_at_max_gen_keeps_file_name},
            {"a_closed_file_with_a_changed_byte_is_noticed", t_a_closed_file_with_a_changed_byte_is_noticed},
            {"a_check_waits_for_its_own_answer", t_a_check_waits_for_its_own_answer},
            {"a_strange_generation_ends_in_a_new_copy", t_a_strange_generation_ends_in_a_new_copy},
            {"one_machine_uses_a_second_folder", t_one_machine_uses_a_second_folder},
            {"a_folder_in_the_followed_one_is_refused", t_a_folder_in_the_followed_one_is_refused},
            {"a_second_machine_joins", t_a_second_machine_joins})
