#include <string.h>
#include <time.h>
#include <unistd.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "tools/nodelab/tests/wirekit.h"

enum { MANY = 200000, HELD = 65536, TRIES = 2000, FRAME = 96, ROUNDS = 30 };

static char sent[MANY];
static char came[MANY];

static void fill(void) {
    for (uint32_t index = 0; index < MANY; index++) {
        sent[index] = (char)(index * 31 + index / 251);
    }
}

static void carry(ctest_t *test, int32_t from, int32_t into, uint32_t len) {
    uint32_t given = 0;
    uint32_t taken = 0;
    for (uint32_t try = 0; try < TRIES && taken < len; try++) {
        given += given < len ? kit_give(from, sent + given, len - given) : 0;
        CHECK(test, wireloop_turn(&kit.wire, 1));
        taken += kit_take(into, came + taken, MANY - taken);
    }
    CHECK_EQ_MEM(test, came, taken, sent, len);
}

static void check_came(ctest_t *test, int32_t from, uint32_t len) {
    kit_turns(test);
    CHECK_EQ_U64(test, kit_take(from, came, MANY), len);
    CHECK(test, memcmp(came, sent, len) == 0);
}

static void t_bytes_arrive_unchanged(ctest_t *test) {
    static const uint32_t pieces[] = {1, 2, 1447, 65535, 65536, 65537, MANY};
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    for (size_t index = 0; index < sizeof pieces / sizeof pieces[0]; index++) {
        carry(test, node, head, pieces[index]);
        carry(test, head, node, pieces[index]);
    }
    CHECK(test, kit_logged("open 2 1\n"));
    kit_stop(test);
}

static void t_a_hold_is_one_way_and_loses_nothing(ctest_t *test) {
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    int32_t other = kit_dial(test, 3, 0);
    int32_t other_head = kit_accept(test);
    kit_rules(test, "2 into hold\n");
    CHECK(test, kit_logged("rule 2 into hold 0\n"));
    CHECK_EQ_U64(test, kit_give(head, sent, 5000), 5000);
    check_came(test, node, 0);
    carry(test, node, head, 5000);
    carry(test, other_head, other, 5000);
    check_came(test, node, 0);
    kit_rules(test, "");
    check_came(test, node, 5000);
    CHECK(test, kit_logged("rule 2 into none 0\n"));
    kit_rules(test, "2 from hold\n");
    CHECK_EQ_U64(test, kit_give(node, sent, 5000), 5000);
    carry(test, head, node, 5000);
    check_came(test, head, 0);
    kit_rules(test, "");
    check_came(test, head, 5000);
    kit_stop(test);
}

static void t_a_side_that_ends_during_a_hold_takes_its_bytes_along(ctest_t *test) {
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    kit_rules(test, "2 into hold\n");
    CHECK_EQ_U64(test, kit_give(head, sent, 100), 100);
    kit_turns(test);
    (void)close(head);
    kit_turns(test);
    kit_rules(test, "2 from hold\n");
    kit_turns(test);
    CHECK_EQ_U64(test, kit_take(node, came, MANY), 0);
    CHECK(test, kit_ended(node));
    CHECK(test, kit_logged("closed 2 1 head_ended dropped=100\n"));
    node = kit_dial(test, 2, 0);
    head = kit_accept(test);
    CHECK_EQ_U64(test, kit_give(node, sent, HELD + 5000), HELD + 5000);
    kit_turns(test);
    (void)close(node);
    kit_turns(test);
    CHECK_EQ_U64(test, kit_take(head, came, MANY), 0);
    CHECK(test, kit_ended(head));
    CHECK(test, kit_logged("closed 2 2 node_ended dropped=65536\n"));
    kit_stop(test);
}

static void t_a_side_that_ends_without_a_hold_leaves_its_bytes(ctest_t *test) {
    uint32_t given;
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    kit_rules(test, "2 from hold\n");
    given = kit_give(head, sent, MANY);
    CHECK(test, given > HELD);
    (void)close(head);
    check_came(test, node, given);
    CHECK(test, kit_ended(node));
    node = kit_dial(test, 2, 0);
    head = kit_accept(test);
    kit_rules(test, "2 into late 300\n");
    CHECK_EQ_U64(test, kit_give(head, sent, 100), 100);
    kit_turns(test);
    (void)close(head);
    CHECK_EQ_U64(test, kit_give(node, sent, 10), 10);
    kit_turns(test);
    CHECK_EQ_U64(test, kit_give(node, sent, 10), 10);
    check_came(test, node, 0);
    kit.now += 300;
    check_came(test, node, 100);
    CHECK(test, kit_ended(node));
    kit_stop(test);
}

static void t_late_bytes_are_late_and_in_order(ctest_t *test) {
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    kit_rules(test, "2 both late 300\n");
    CHECK_EQ_U64(test, kit_give(head, sent, 50), 50);
    CHECK_EQ_U64(test, kit_give(node, sent, 60), 60);
    kit_turns(test);
    kit.now += 1;
    CHECK_EQ_U64(test, kit_give(head, sent + 50, 50), 50);
    kit_turns(test);
    kit.now += 298;
    check_came(test, node, 0);
    check_came(test, head, 0);
    kit.now += 1;
    check_came(test, node, 50);
    check_came(test, head, 60);
    kit.now += 1;
    kit_turns(test);
    CHECK_EQ_U64(test, kit_take(node, came, MANY), 50);
    CHECK_EQ_MEM(test, came, 50, sent + 50, 50);
    kit_stop(test);
}

static void check_break(ctest_t *test, int32_t from, int32_t into) {
    CHECK_EQ_U64(test, kit_give(from, sent, 699), 699);
    check_came(test, into, 699);
    CHECK(test, !kit_ended(from));
    CHECK_EQ_U64(test, kit_give(from, sent + 699, 10), 10);
    kit_turns(test);
    CHECK_EQ_U64(test, kit_take(into, came, MANY), 1);
    CHECK_EQ_MEM(test, came, 1, sent + 699, 1);
    CHECK(test, kit_ended(from));
    CHECK(test, kit_ended(into));
}

static void t_a_break_cuts_inside_the_given_byte(ctest_t *test) {
    fill();
    kit_start(test);
    kit_rules(test, "2 both break 700\n");
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    check_break(test, node, head);
    CHECK(test, kit_logged("closed 2 1 break dropped=9\n"));
    node = kit_dial(test, 2, 0);
    head = kit_accept(test);
    check_break(test, head, node);
    CHECK(test, kit_logged("closed 2 2 break dropped=9\n"));
    kit_stop(test);
}

static uint32_t talk(ctest_t *test, int32_t node, int32_t head) {
    for (uint32_t round = 0; round < ROUNDS; round++) {
        CHECK_EQ_U64(test, kit_give(node, sent, FRAME), FRAME);
        check_came(test, head, FRAME);
        CHECK_EQ_U64(test, kit_give(head, sent, FRAME), FRAME);
        check_came(test, node, FRAME);
    }
    return ROUNDS * FRAME;
}

static void give_two(ctest_t *test, int32_t head) {
    CHECK_EQ_U64(test, kit_give(head, sent, FRAME), FRAME);
    CHECK(test, wireloop_turn(&kit.wire, 1));
    CHECK_EQ_U64(test, kit_give(head, sent + FRAME, FRAME), FRAME);
}

static void t_a_small_frame_does_not_wait_for_the_one_before(ctest_t *test) {
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    (void)talk(test, node, head);
    give_two(test, head);
    CHECK(test, wireloop_turn(&kit.wire, 1));
    CHECK_EQ_U64(test, kit_take(node, came, MANY), 2 * FRAME);
    kit_stop(test);
}

static void t_a_break_is_exact_while_the_node_talks(ctest_t *test) {
    fill();
    kit_start(test);
    kit_rules(test, "2 into break 3030\n");
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    CHECK_EQ_U64(test, talk(test, node, head), 2880);
    give_two(test, head);
    CHECK_EQ_U64(test, kit_give(node, sent, FRAME), FRAME);
    check_came(test, node, 3030 - 2880);
    CHECK(test, kit_ended(node));
    CHECK(test, kit_logged("closed 2 1 break dropped=42\n"));
    kit_stop(test);
}

static void t_the_last_frame_arrives_while_the_node_is_held(ctest_t *test) {
    fill();
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    (void)talk(test, node, head);
    kit_rules(test, "2 from hold\n");
    CHECK(test, kit_give(node, sent, MANY) > HELD);
    kit_turns(test);
    give_two(test, head);
    (void)close(head);
    check_came(test, node, 2 * FRAME);
    CHECK(test, kit_ended(node));
    kit_stop(test);
}

static uint32_t pour(ctest_t *test, int32_t into) {
    uint32_t given = 0;
    for (uint32_t try = 0; try < TRIES; try++) {
        given += kit_give(into, sent, 1000);
        CHECK(test, wireloop_turn(&kit.wire, 0));
    }
    return given;
}

static void drain(ctest_t *test, int32_t from, uint32_t len) {
    uint32_t taken = 0;
    for (uint32_t try = 0; try < TRIES && taken < len; try++) {
        CHECK(test, wireloop_turn(&kit.wire, 1));
        taken += kit_take(from, came, MANY);
    }
    CHECK_EQ_U64(test, taken, len);
}

static void t_a_slow_node_gets_all_before_the_end(ctest_t *test) {
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    kit_rules(test, "2 from hold\n");
    while (kit_give(node, sent, MANY) > 0) {
        kit_turns(test);
    }
    uint32_t given = pour(test, head);
    CHECK(test, given > MANY);
    (void)close(head);
    kit_turns(test);
    CHECK(test, kit_logged("closed 2 1 head_ended dropped=65536\n"));
    CHECK(test, kit_give(node, sent, MANY) > 0);
    drain(test, node, given);
    CHECK(test, kit_ended(node));
    kit_stop(test);
}

static int32_t cut(ctest_t *test, uint32_t node) {
    int32_t caller = kit_dial(test, node, 0);
    int32_t head = kit_accept(test);
    (void)close(head);
    kit_turns(test);
    CHECK(test, kit_ended(caller));
    return caller;
}

static bool is_cut_off(ctest_t *test, int32_t node) {
    (void)kit_give(node, sent, 1);
    kit_turns(test);
    return kit_give(node, sent, 1) == 0;
}

static void t_a_node_that_does_not_end_is_cut_after_two_seconds(ctest_t *test) {
    kit_start(test);
    int32_t node = cut(test, 2);
    kit.now += WIRE_LEAVE_MS - 1;
    kit_turns(test);
    CHECK(test, !is_cut_off(test, node));
    kit.now += 1;
    kit_turns(test);
    CHECK(test, is_cut_off(test, node));
    node = cut(test, 3);
    CHECK(test, kit.wire.leaves[0].until_ms != 0);
    (void)close(node);
    kit_turns(test);
    CHECK_EQ_U64(test, kit.wire.leaves[0].until_ms, 0);
    kit_stop(test);
}

static void t_the_seventeenth_leaver_cuts_the_first(ctest_t *test) {
    int32_t nodes[WIRE_JOINS + 1];
    kit_start(test);
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        nodes[index] = cut(test, 2 + index);
        kit.now += 1;
    }
    CHECK(test, !is_cut_off(test, nodes[0]));
    nodes[WIRE_JOINS] = cut(test, 99);
    CHECK(test, is_cut_off(test, nodes[0]));
    CHECK(test, !is_cut_off(test, nodes[1]));
    CHECK(test, !is_cut_off(test, nodes[WIRE_JOINS]));
    kit_stop(test);
}

static uint32_t give_all(ctest_t *test, int32_t into) {
    uint32_t given = 0;
    for (uint32_t try = 0; try < 20; try++) {
        given += kit_give(into, sent, 1000);
        CHECK(test, wireloop_turn(&kit.wire, 0));
    }
    while (kit_give(into, sent, 1000) == 1000) {
        given += 1000;
    }
    return given;
}

static void t_a_full_side_stops_reading(ctest_t *test) {
    uint32_t given;
    uint32_t taken = 0;
    memset(sent, 's', sizeof sent);
    kit_start(test);
    int32_t node = kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    kit_rules(test, "2 into hold\n");
    given = give_all(test, head);
    kit_turns(test);
    given += give_all(test, head);
    kit_turns(test);
    CHECK_EQ_U64(test, kit.wire.joins[0].passes[WIRE_INTO].held, HELD);
    CHECK_EQ_U64(test, kit_give(head, sent, MANY) > 0 ? 0 : HELD, HELD);
    CHECK(test, given > HELD);
    kit_rules(test, "");
    for (uint32_t try = 0; try < TRIES && taken < given; try++) {
        CHECK(test, wireloop_turn(&kit.wire, 1));
        taken += kit_take(node, came, MANY);
    }
    CHECK_EQ_U64(test, taken, given);
    kit_stop(test);
}

static void t_nobody_behind_the_socket_closes_the_caller(ctest_t *test) {
    kit_start(test);
    (void)close(kit.head);
    int32_t node = kit_dial(test, 2, 0);
    kit_turns(test);
    CHECK(test, kit_ended(node));
    CHECK(test, kit_logged("refused 2 nobody\n"));
    CHECK_EQ_I64(test, unlink("head"), 0);
    kit_listen(test, 0);
    int32_t first = kit_dial(test, 3, 0);
    kit_turns(test);
    int32_t second = kit_dial(test, 4, 0);
    kit_turns(test);
    CHECK(test, kit_ended(second));
    CHECK(test, kit_logged("refused 4 nobody\n"));
    CHECK(test, !kit_ended(first));
    kit_stop(test);
}

static void t_sixteen_connections_pass_and_the_next_is_closed(ctest_t *test) {
    int32_t nodes[WIRE_JOINS];
    int32_t heads[WIRE_JOINS];
    fill();
    kit_start(test);
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        nodes[index] = kit_dial(test, 2 + index, 0);
        heads[index] = kit_accept(test);
    }
    int32_t next = kit_dial(test, 99, 0);
    kit_turns(test);
    CHECK(test, kit_ended(next));
    CHECK(test, kit_logged("refused 99 full\n"));
    for (uint32_t index = 0; index < WIRE_JOINS; index++) {
        carry(test, nodes[index], heads[index], 1 + index);
    }
    (void)close(nodes[7]);
    kit_turns(test);
    next = kit_dial(test, 99, 0);
    carry(test, next, kit_accept(test), 100);
    kit_stop(test);
}

static void check_waits(ctest_t *test) {
    static posix_clock_t steady;
    CHECK(test, posix_clock_init_real(&steady));
    ports_clock_t clock = posix_clock_port(&steady);
    uint64_t start = clock.ops->now_ms(clock.ctx);
    CHECK(test, wireloop_turn(&kit.wire, 30));
    CHECK(test, clock.ops->now_ms(clock.ctx) >= start + 29);
}

static void t_nothing_to_do_is_waiting(ctest_t *test) {
    memset(sent, 's', sizeof sent);
    kit_start(test);
    check_waits(test);
    (void)kit_dial(test, 2, 0);
    int32_t head = kit_accept(test);
    check_waits(test);
    kit_rules(test, "2 into hold\n");
    (void)give_all(test, head);
    kit_turns(test);
    check_waits(test);
    kit_rules(test, "2 into late 500\n");
    check_waits(test);
    kit.now += 500;
    int32_t node = kit_dial(test, 3, 0);
    head = kit_accept(test);
    kit_rules(test, "3 into late 500\n");
    CHECK_EQ_U64(test, kit_give(head, sent, 10), 10);
    (void)close(head);
    kit_turns(test);
    check_waits(test);
    CHECK_EQ_U64(test, kit_give(node, sent, 10), 10);
    kit_turns(test);
    check_waits(test);
    kit_stop(test);
}

CTEST_SUITE("wireloop",
            {"bytes_arrive_unchanged", t_bytes_arrive_unchanged},
            {"a_hold_is_one_way_and_loses_nothing", t_a_hold_is_one_way_and_loses_nothing},
            {"a_side_that_ends_during_a_hold_takes_its_bytes_along", t_a_side_that_ends_during_a_hold_takes_its_bytes_along},
            {"a_side_that_ends_without_a_hold_leaves_its_bytes", t_a_side_that_ends_without_a_hold_leaves_its_bytes},
            {"late_bytes_are_late_and_in_order", t_late_bytes_are_late_and_in_order},
            {"a_break_cuts_inside_the_given_byte", t_a_break_cuts_inside_the_given_byte},
            {"a_small_frame_does_not_wait_for_the_one_before", t_a_small_frame_does_not_wait_for_the_one_before},
            {"a_break_is_exact_while_the_node_talks", t_a_break_is_exact_while_the_node_talks},
            {"the_last_frame_arrives_while_the_node_is_held", t_the_last_frame_arrives_while_the_node_is_held},
            {"a_slow_node_gets_all_before_the_end", t_a_slow_node_gets_all_before_the_end},
            {"a_node_that_does_not_end_is_cut_after_two_seconds", t_a_node_that_does_not_end_is_cut_after_two_seconds},
            {"the_seventeenth_leaver_cuts_the_first", t_the_seventeenth_leaver_cuts_the_first},
            {"a_full_side_stops_reading", t_a_full_side_stops_reading},
            {"nobody_behind_the_socket_closes_the_caller", t_nobody_behind_the_socket_closes_the_caller},
            {"sixteen_connections_pass_and_the_next_is_closed", t_sixteen_connections_pass_and_the_next_is_closed},
            {"nothing_to_do_is_waiting", t_nothing_to_do_is_waiting})
