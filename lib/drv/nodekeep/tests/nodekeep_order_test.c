#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

enum { SEQ = 11, OTHER = 12, SHORT_MS = 10, HALF = KIT_MEMORY / 2, FULL = NODEWORK_TRIES_MOST };

static kit bench;

static bool begin(void) {
    return nodekeep_kit_open(&bench) && kit_order(&bench, NODEWORK_RUN, SEQ);
}

static bool order(uint8_t verb, uint64_t seq) {
    const uint32_t refusals = bench.refusals;
    return kit_order(&bench, verb, seq) && bench.refusals == refusals;
}

static bool order_is_refused(uint8_t verb, uint64_t seq, uint8_t reason) {
    const uint32_t refusals = bench.refusals;
    return kit_order(&bench, verb, seq) && kit_refused(&bench, refusals + 1u, seq, reason);
}

static bool comes_to(uint64_t milliseconds, uint8_t phase, uint8_t cause) {
    return kit_pass(&bench, milliseconds) && kit_shows(&bench, SEQ, phase, cause);
}

static uint32_t tries_after(uint64_t milliseconds) {
    return kit_pass(&bench, milliseconds) ? bench.head.count : UINT32_MAX;
}

static bool restart_and_stop(void) {
    return nodekeep_kit_restart(&bench) && order(NODEWORK_STOP, SEQ);
}

static bool has_files(void) {
    world *place = &bench.place;
    return world_holds(place, SEQ, ATTEMPTFILE_SPEC) && world_holds(place, SEQ, ATTEMPTFILE_STARTED) && world_holds(place, SEQ, ATTEMPTFILE_END);
}

static bool has_no_file(void) {
    world *place = &bench.place;
    return !world_holds(place, SEQ, ATTEMPTFILE_SPEC) && !world_holds(place, SEQ, ATTEMPTFILE_STARTED) && !world_holds(place, SEQ, ATTEMPTFILE_END);
}

static void t_the_same_order_twice_starts_one_box(ctest_t *test) {
    CHECK(test, begin() && order(NODEWORK_RUN, SEQ));
    CHECK_EQ_U64(test, bench.place.starts, 1);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_RUNNING, 0) && order(NODEWORK_RUN, SEQ));
    CHECK(test, comes_to(1000, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT) && order(NODEWORK_RUN, SEQ));
    CHECK(test, comes_to(1000, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
    CHECK_EQ_U64(test, bench.place.starts, 1);
}

static void t_the_end_carries_its_figures(ctest_t *test) {
    nodework_seen seen;
    CHECK(test, begin() && kit_pass(&bench, 2000));
    seen = kit_seen(&bench, SEQ);
    CHECK(test, seen.key.cluster == WORLD_CLUSTER && seen.key.epoch == WORLD_EPOCH);
    CHECK_EQ_I64(test, seen.code, 7);
    CHECK_EQ_U64(test, seen.cpu_ms, 5);
    CHECK_EQ_U64(test, seen.peak_kib, 6);
    CHECK(test, seen.result_digest[0] == 9 && seen.spec_digest[0] == 1);
}

static void late_order(ctest_t *test, uint8_t reason, bool restarts) {
    const bool full = reason == NODEWORK_NO_ROOM;
    CHECK(test, nodekeep_kit_open(&bench));
    bench.want.demand.memory_bytes = full ? KIT_MEMORY + 1 : 1;
    CHECK(test, order_is_refused(full ? NODEWORK_RUN : NODEWORK_STOP, SEQ, reason) && world_is_closed(&bench.place, SEQ));
    if (restarts) CHECK(test, nodekeep_kit_restart(&bench));
    bench.want.demand.memory_bytes = 1;
    CHECK(test, order_is_refused(NODEWORK_RUN, SEQ, NODEWORK_CLOSED) && kit_pass(&bench, 1000));
    CHECK_EQ_U64(test, bench.head.count, 0);
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 0);
}

static void t_a_late_order_after_a_no_starts_nothing(ctest_t *test) {
    late_order(test, NODEWORK_NO_ROOM, false);
    late_order(test, NODEWORK_NO_ROOM, true);
    late_order(test, NODEWORK_STOPPED, false);
    late_order(test, NODEWORK_STOPPED, true);
}

static void stop_starting(ctest_t *test, bool restarts, uint64_t more_ms) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 5000;
    bench.place.holds_stops = true;
    CHECK(test, order(NODEWORK_RUN, SEQ) && comes_to(SHORT_MS, NODEWORK_ACCEPTED, 0));
    CHECK(test, order(NODEWORK_STOP, SEQ) && kit_pass(&bench, 1000));
    CHECK_EQ_U64(test, world_is_closed(&bench.place, SEQ), 0);
    CHECK_EQ_U64(test, bench.place.stops, 1);
    if (restarts) CHECK(test, restart_and_stop());
    CHECK(test, kit_pass(&bench, more_ms));
    CHECK_EQ_U64(test, bench.refusals, 0);
    world_let_stop(&bench.place);
    CHECK(test, kit_pass(&bench, SHORT_MS));
}

static void t_a_stop_while_a_box_is_starting_is_answered_only_when_it_is_gone(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        stop_starting(test, round == 1u, 1000);
        CHECK(test, kit_refused(&bench, 1, SEQ, NODEWORK_STOPPED) && has_no_file());
        CHECK_EQ_U64(test, kit_begun(&bench, SEQ) + bench.head.count, 0);
        stop_starting(test, round == 1u, 4000);
        CHECK(test, kit_shows(&bench, SEQ, NODEWORK_ENDED, NODEWORK_CAUSE_STOPPED) && bench.refusals == 0u);
        CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
    }
}

static void appear_late(ctest_t *test, uint8_t verb) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.endless = true;
    bench.place.late_seq = SEQ;
    bench.want.demand.memory_bytes = KIT_MEMORY + 1;
    CHECK(test, order(verb, SEQ) && world_is_closed(&bench.place, SEQ));
}

static void t_a_box_that_appears_after_closed_is_not_answered_with_a_no(ctest_t *test) {
    appear_late(test, NODEWORK_RUN);
    CHECK_EQ_U64(test, bench.place.stops, 0);
    CHECK(test, comes_to(SHORT_MS, NODEWORK_RUNNING, 0) && bench.refusals == 0u);
    appear_late(test, NODEWORK_STOP);
    CHECK_EQ_U64(test, bench.place.stops, 1);
    CHECK(test, kit_pass(&bench, SHORT_MS) && kit_refused(&bench, 1, SEQ, NODEWORK_STOPPED));
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 0);
}

static void t_a_late_order_after_forget_starts_nothing(ctest_t *test) {
    CHECK(test, begin() && kit_pass(&bench, 2000) && order(NODEWORK_FORGET, SEQ));
    CHECK_EQ_U64(test, tries_after(SHORT_MS), 0);
    CHECK(test, order_is_refused(NODEWORK_RUN, SEQ, NODEWORK_CLOSED) && nodekeep_kit_restart(&bench));
    CHECK(test, order_is_refused(NODEWORK_RUN, SEQ, NODEWORK_CLOSED) && order(NODEWORK_FORGET, OTHER));
    CHECK(test, order_is_refused(NODEWORK_RUN, OTHER, NODEWORK_CLOSED));
    CHECK_EQ_U64(test, tries_after(1000), 0);
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
    CHECK_EQ_U64(test, kit_begun(&bench, OTHER), 0);
}

static void t_forget_asks_the_box_port_first_and_deletes_all_files(ctest_t *test) {
    CHECK(test, begin() && kit_pass(&bench, 2000));
    bench.place.refuses_forget = true;
    CHECK(test, order(NODEWORK_FORGET, SEQ) && world_is_closed(&bench.place, SEQ));
    CHECK(test, has_files());
    CHECK_EQ_U64(test, bench.place.lives[SEQ].forgotten, 0);
    bench.place.refuses_forget = false;
    CHECK(test, order(NODEWORK_FORGET, SEQ) && has_no_file());
    CHECK_EQ_U64(test, bench.place.lives[SEQ].forgotten, 1);
    CHECK_EQ_U64(test, bench.place.forgot_without_end, 0);
}

static void t_forget_of_a_try_that_has_not_ended_changes_nothing(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 1000;
    CHECK(test, order(NODEWORK_RUN, SEQ) && order(NODEWORK_FORGET, SEQ) && !world_is_closed(&bench.place, SEQ));
    CHECK(test, kit_pass(&bench, 1500) && order(NODEWORK_FORGET, SEQ) && !world_is_closed(&bench.place, SEQ));
    CHECK(test, comes_to(1000, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
}

static void t_other_work_under_the_same_key_is_refused(ctest_t *test) {
    CHECK(test, begin());
    bench.want.spec_digest[0] = 2;
    CHECK(test, order_is_refused(NODEWORK_RUN, SEQ, NODEWORK_OTHER_WORK) && !world_is_closed(&bench.place, SEQ));
    CHECK(test, kit_pass(&bench, 2000) && order_is_refused(NODEWORK_RUN, SEQ, NODEWORK_OTHER_WORK));
    bench.want.spec_digest[0] = 0;
    CHECK(test, order(NODEWORK_RUN, SEQ));
    CHECK_EQ_U64(test, kit_seen(&bench, SEQ).spec_digest[0], 1);
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
}

static void fill(ctest_t *test, const nodework_demand *demand) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.start_ms = 500;
    bench.want.demand = (nodework_demand){HALF, HALF, HALF, HALF, HALF};
    CHECK(test, order(NODEWORK_RUN, SEQ));
    bench.want.demand = *demand;
}

static void t_each_part_of_the_room_counts(ctest_t *test) {
    static const nodework_demand more[] = {
        {HALF + 1, HALF, HALF, HALF, HALF}, {HALF, HALF + 1, HALF, HALF, HALF}, {HALF, HALF, HALF + 1, HALF, HALF},
        {HALF, HALF, HALF, HALF + 1, HALF}, {HALF, HALF, HALF, HALF, HALF + 1}};
    for (uint32_t index = 0; index < sizeof more / sizeof more[0]; index++) {
        fill(test, &more[index]);
        CHECK(test, order_is_refused(NODEWORK_RUN, OTHER, NODEWORK_NO_ROOM) && comes_to(1000, NODEWORK_RUNNING, 0));
        CHECK(test, order_is_refused(NODEWORK_RUN, OTHER + 1, NODEWORK_NO_ROOM) && kit_pass(&bench, 1000));
        CHECK(test, order(NODEWORK_RUN, OTHER + 2));
    }
}

static void t_the_room_can_be_used_to_the_last_byte_also_after_a_restart(ctest_t *test) {
    fill(test, &(nodework_demand){HALF, HALF, HALF, HALF, HALF});
    CHECK(test, nodekeep_kit_restart(&bench) && order(NODEWORK_RUN, OTHER));
    CHECK(test, order_is_refused(NODEWORK_RUN, OTHER + 1, NODEWORK_NO_ROOM));
}

static void t_an_ended_try_keeps_its_place_until_it_is_forgotten(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    for (uint64_t seq = 1; seq <= FULL; seq++) CHECK(test, order(NODEWORK_RUN, seq));
    CHECK_EQ_U64(test, tries_after(2000), FULL);
    CHECK(test, order_is_refused(NODEWORK_RUN, FULL + 1, NODEWORK_NO_ROOM) && nodekeep_kit_restart(&bench));
    CHECK_EQ_U64(test, tries_after(1), FULL);
    CHECK(test, order(NODEWORK_FORGET, 3) && order(NODEWORK_RUN, FULL + 2));
    CHECK_EQ_U64(test, tries_after(2000), FULL);
    CHECK(test, kit_shows(&bench, FULL + 2, NODEWORK_ENDED, NODEWORK_CAUSE_EXIT));
}

static bool is_ignored(const nodework_want *want) {
    return kit_send_want(&bench, want) && kit_pass(&bench, 1000) && bench.place.starts == 0u && bench.refusals == 0u && bench.head.count == 0u;
}

static void t_orders_for_others_are_ignored(ctest_t *test) {
    nodework_want want;
    CHECK(test, nodekeep_kit_open(&bench));
    want = bench.want;
    want.verb = NODEWORK_RUN;
    want.key = (nodework_key){SEQ, WORLD_CLUSTER, WORLD_EPOCH + 1};
    CHECK(test, is_ignored(&want));
    want.key = (nodework_key){SEQ, WORLD_CLUSTER + 1, WORLD_EPOCH};
    CHECK(test, is_ignored(&want));
    want.key = (nodework_key){SEQ, WORLD_CLUSTER, WORLD_EPOCH};
    want.node = KIT_NODE + 1;
    CHECK(test, is_ignored(&want));
    want.node = KIT_NODE;
    want.wall_limit_ms = 0;
    CHECK(test, is_ignored(&want));
    CHECK(test, nodekeep_take(&bench.node, (const unsigned char *)"no frame", 8));
}

static void t_a_box_that_did_not_start_is_started_by_the_next_order(ctest_t *test) {
    CHECK(test, nodekeep_kit_open(&bench));
    bench.place.refuses_start = true;
    CHECK(test, order(NODEWORK_RUN, SEQ) && comes_to(1000, NODEWORK_ACCEPTED, 0));
    bench.place.refuses_start = false;
    CHECK(test, order(NODEWORK_RUN, SEQ) && kit_pass(&bench, 1000));
    CHECK_EQ_U64(test, kit_begun(&bench, SEQ), 1);
}

CTEST_SUITE("nodekeep_order",
            {"the_same_order_twice_starts_one_box", t_the_same_order_twice_starts_one_box},
            {"the_end_carries_its_figures", t_the_end_carries_its_figures},
            {"a_late_order_after_a_no_starts_nothing", t_a_late_order_after_a_no_starts_nothing},
            {"a_stop_while_a_box_is_starting_is_answered_only_when_it_is_gone",
             t_a_stop_while_a_box_is_starting_is_answered_only_when_it_is_gone},
            {"a_box_that_appears_after_closed_is_not_answered_with_a_no", t_a_box_that_appears_after_closed_is_not_answered_with_a_no},
            {"a_late_order_after_forget_starts_nothing", t_a_late_order_after_forget_starts_nothing},
            {"forget_asks_the_box_port_first_and_deletes_all_files", t_forget_asks_the_box_port_first_and_deletes_all_files},
            {"forget_of_a_try_that_has_not_ended_changes_nothing", t_forget_of_a_try_that_has_not_ended_changes_nothing},
            {"other_work_under_the_same_key_is_refused", t_other_work_under_the_same_key_is_refused},
            {"each_part_of_the_room_counts", t_each_part_of_the_room_counts},
            {"the_room_can_be_used_to_the_last_byte_also_after_a_restart", t_the_room_can_be_used_to_the_last_byte_also_after_a_restart},
            {"an_ended_try_keeps_its_place_until_it_is_forgotten", t_an_ended_try_keeps_its_place_until_it_is_forgotten},
            {"orders_for_others_are_ignored", t_orders_for_others_are_ignored},
            {"a_box_that_did_not_start_is_started_by_the_next_order", t_a_box_that_did_not_start_is_started_by_the_next_order})
