#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

enum { SEQ = 31 };

static kit bench;

static uint32_t reports_after(uint64_t milliseconds) {
    return kit_pass(&bench, milliseconds) ? bench.reports : UINT32_MAX;
}

static uint32_t beats_after(uint64_t milliseconds) {
    return kit_pass(&bench, milliseconds) ? bench.beats : UINT32_MAX;
}

static bool numbers(uint64_t starts, uint64_t number) {
    return bench.head.starts == starts && bench.head.number == number && bench.head.boot == bench.place.machine.boot;
}

static bool echoes(uint64_t starts, uint64_t heard_ms, uint64_t own_ms) {
    return bench.beat.heard_starts == starts && bench.beat.heard_ms == heard_ms && bench.beat.own_ms == own_ms;
}

static void t_a_report_goes_out_each_minute(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    CHECK_EQ_U64(test, reports_after(0), 1);
    CHECK_EQ_U64(test, reports_after(NODEKEEP_REPORT_MS - 1), 1);
    CHECK_EQ_U64(test, reports_after(1), 2);
    CHECK_EQ_U64(test, reports_after(NODEKEEP_REPORT_MS - 1), 2);
    CHECK_EQ_U64(test, reports_after(1), 3);
}

static void t_a_report_goes_out_at_each_change(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
    bench.place.start_ms = 500;
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ));
    CHECK_EQ_U64(test, reports_after(0), 2);
    CHECK_EQ_U64(test, kit_seen(&bench, SEQ).phase, NODEWORK_ACCEPTED);
    CHECK_EQ_U64(test, reports_after(499), 2);
    CHECK_EQ_U64(test, reports_after(1), 3);
    CHECK_EQ_U64(test, kit_seen(&bench, SEQ).phase, NODEWORK_RUNNING);
    CHECK(test, kit_order(&bench, NODEWORK_RUN, SEQ));
    CHECK_EQ_U64(test, reports_after(999), 3);
    CHECK_EQ_U64(test, reports_after(1), 4);
    CHECK_EQ_U64(test, kit_seen(&bench, SEQ).phase, NODEWORK_ENDED);
    CHECK_EQ_U64(test, reports_after(1000), 4);
    CHECK(test, kit_order(&bench, NODEWORK_FORGET, SEQ));
    CHECK_EQ_U64(test, reports_after(0), 5);
}

static void t_a_report_says_who_and_how_large_the_node_is(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0) && numbers(1, 1));
    CHECK_EQ_U64(test, bench.head.node, KIT_NODE);
    CHECK_EQ_U64(test, bench.head.size.memory_bytes + bench.head.size.disk_operations, 2 * KIT_MEMORY);
    CHECK_EQ_U64(test, reports_after(NODEKEEP_REPORT_MS), 2);
    CHECK(test, numbers(1, 2) && nodekeep_kit_restart(&bench));
    CHECK_EQ_U64(test, reports_after(0), 3);
    CHECK(test, numbers(2, 1) && kit_reboot(&bench));
    CHECK_EQ_U64(test, reports_after(0), 4);
    CHECK(test, numbers(3, 1));
    CHECK_EQ_U64(test, bench.bad_frames, 0);
}

static void t_a_report_goes_out_when_the_head_was_started_anew(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0));
    CHECK(test, kit_head_beat(&bench, 4, 100));
    CHECK_EQ_U64(test, reports_after(0), 2);
    CHECK(test, kit_head_beat(&bench, 4, 200));
    CHECK_EQ_U64(test, reports_after(0), 2);
    CHECK(test, kit_head_beat(&bench, 5, 7));
    CHECK_EQ_U64(test, reports_after(0), 3);
    CHECK(test, kit_head_beat(&bench, 4, 300));
    CHECK_EQ_U64(test, reports_after(0), 3);
}

static void t_a_beat_goes_out_every_two_seconds_with_the_echo(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench) && kit_pass(&bench, 0) && echoes(0, 0, 0));
    CHECK(test, kit_head_beat(&bench, 4, 900) && kit_head_beat(&bench, 4, 800));
    CHECK_EQ_U64(test, beats_after(1999), 1);
    CHECK_EQ_U64(test, beats_after(1), 2);
    CHECK(test, echoes(4, 900, 2000));
    CHECK(test, kit_head_beat(&bench, 5, 10) && kit_head_beat(&bench, 4, 950));
    CHECK_EQ_U64(test, beats_after(2000), 3);
    CHECK(test, echoes(5, 10, 4000));
    CHECK_EQ_U64(test, bench.beat.node, KIT_NODE);
    CHECK_EQ_U64(test, bench.beat.starts, 1);
    CHECK_EQ_U64(test, bench.beat.boot, bench.place.machine.boot);
}

static void t_a_report_that_was_not_sent_comes_with_the_next_turn(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.line_down = true;
    CHECK_EQ_U64(test, reports_after(0), 0);
    CHECK_EQ_U64(test, bench.node.unsent, 2);
    bench.line_down = false;
    CHECK_EQ_U64(test, reports_after(1), 1);
    CHECK_EQ_U64(test, reports_after(1), 1);
    CHECK_EQ_U64(test, bench.node.unsent, 2);
}

CTEST_SUITE("nodekeep_sign",
            {"a_report_goes_out_each_minute", t_a_report_goes_out_each_minute},
            {"a_report_goes_out_at_each_change", t_a_report_goes_out_at_each_change},
            {"a_report_says_who_and_how_large_the_node_is", t_a_report_says_who_and_how_large_the_node_is},
            {"a_report_goes_out_when_the_head_was_started_anew", t_a_report_goes_out_when_the_head_was_started_anew},
            {"a_beat_goes_out_every_two_seconds_with_the_echo", t_a_beat_goes_out_every_two_seconds_with_the_echo},
            {"a_report_that_was_not_sent_comes_with_the_next_turn", t_a_report_that_was_not_sent_comes_with_the_next_turn})
