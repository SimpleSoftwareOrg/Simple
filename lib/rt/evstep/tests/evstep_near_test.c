#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { STEP_SEQ = 43, FLIP = 0x20, WATCH_CAP = 8, NOT_FOUND = WATCH_CAP };

static evstep_near near;
static evstep_watch watches[WATCH_CAP];
static const evstep_near_room room = {watches, WATCH_CAP, NULL, 0};
static const evstep_near_room tight = {watches, BULK_STATES - 1u, NULL, 0};
static const evstep_near_room exact = {watches, BULK_STATES, NULL, 0};

static lab_kit *near_open(const bulk_layout *layout) {
    return bulk_open(layout);
}

static void near_prepare(lab_kit *kit) {
    bulk_prepare(kit, STEP_SEQ);
    kit->engine.near = &near;
    (void)evstep_near_init(&near, &room, &kit->plan);
}

static uint32_t watch_of(const bulk_layout *layout, uint16_t state) {
    for (uint32_t index = 0; index < near.count; index++) {
        if (near.watches[index].state == layout->states[state].bytes) return index;
    }
    return NOT_FOUND;
}

static uint16_t state_at(const bulk_layout *layout, uint32_t watch) {
    for (uint16_t state = 0; state < BULK_STATES; state++) {
        if (watch < near.count && near.watches[watch].state == layout->states[state].bytes) return state;
    }
    return BULK_STATES;
}

static bulk_write neighbour_edge(const bulk_layout *layout) {
    uint32_t home = watch_of(layout, BULK_KEEP_STATE);
    bool upper = home + 1u < near.count;
    uint16_t state = state_at(layout, upper ? home + 1u : home - 1u);
    uint32_t offset = upper ? 0 : layout->states[state].count - 1u;
    return (bulk_write){.state = state, .offset = offset, .mask = FLIP};
}

static evstep_rc run_with(lab_kit *kit, bulk_writer writer, const bulk_write *write) {
    near_prepare(kit);
    bulk_arm(writer, write);
    return evstep_kit_run(kit);
}

static void t_watches_are_every_stateful_instance_in_address_order(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    near_prepare(kit);
    CHECK_EQ_U64(test, near.count, BULK_STATES);
    for (uint32_t index = 1; index < near.count; index++) {
        CHECK(test, (uintptr_t)near.watches[index - 1u].state < (uintptr_t)near.watches[index].state);
    }
    CHECK(test, !evstep_near_init(&near, &tight, &kit->plan));
    CHECK(test, evstep_near_init(&near, &exact, &kit->plan));
}

static void t_a_fold_overrun_into_its_neighbour_is_refused_at_the_step(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    bulk_write write;
    near_prepare(kit);
    write = neighbour_edge(&bulk_small);
    CHECK(test, write.state < BULK_STATES);
    CHECK(test, bulk_refused_by(kit, run_with(kit, BULK_BY_FOLD, &write), BULK_KEEP_INSTANCE));
}

static void t_a_fold_write_outside_its_selector_is_refused_at_the_step(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    bulk_write write = {.state = BULK_KEEP_STATE, .offset = BULK_OWNED_AT - 1u, .mask = FLIP};
    CHECK(test, bulk_refused_by(kit, run_with(kit, BULK_BY_FOLD, &write), BULK_KEEP_INSTANCE));
}

static void t_a_fold_write_into_its_own_bytes_keeps_the_watch_whole(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    bulk_write write = {.state = BULK_KEEP_STATE, .offset = BULK_OWNED_AT + 1u, .mask = FLIP};
    CHECK_EQ_U64(test, run_with(kit, BULK_BY_FOLD, &write), EVSTEP_DONE);
    CHECK(test, evstep_near_holds(&near));
}

static void t_a_far_write_passes_the_step_and_fails_the_group_check(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_large);
    bulk_write write = {.state = BULK_LATE_STATE, .offset = bulk_large.states[BULK_LATE_STATE].count / 2u,
                        .mask = FLIP};
    CHECK_EQ_U64(test, run_with(kit, BULK_BY_FOLD, &write), EVSTEP_DONE);
    CHECK(test, !evstep_near_holds(&near));
    CHECK(test, near.broken);
    evstep_near_rescan(&near);
    CHECK(test, evstep_near_holds(&near));
}

static void t_a_handler_write_anywhere_fails_the_group_check(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    bulk_write write = {.state = BULK_FAR_STATE, .offset = 1, .mask = FLIP};
    CHECK_EQ_U64(test, run_with(kit, BULK_BY_HANDLER, &write), EVSTEP_DONE);
    CHECK(test, !evstep_near_holds(&near));
}

static void t_a_write_left_in_the_folded_state_is_found_at_the_group_check(ctest_t *test) {
    lab_kit *kit = near_open(&bulk_small);
    near_prepare(kit);
    bulk_small.states[BULK_KEEP_STATE].bytes[0] ^= FLIP;
    CHECK_EQ_U64(test, evstep_kit_run(kit), EVSTEP_DONE);
    CHECK(test, !evstep_near_holds(&near));
}

CTEST_SUITE("evstep_near",
            {"watches_are_every_stateful_instance_in_address_order",
             t_watches_are_every_stateful_instance_in_address_order},
            {"a_fold_overrun_into_its_neighbour_is_refused_at_the_step",
             t_a_fold_overrun_into_its_neighbour_is_refused_at_the_step},
            {"a_fold_write_outside_its_selector_is_refused_at_the_step",
             t_a_fold_write_outside_its_selector_is_refused_at_the_step},
            {"a_fold_write_into_its_own_bytes_keeps_the_watch_whole",
             t_a_fold_write_into_its_own_bytes_keeps_the_watch_whole},
            {"a_far_write_passes_the_step_and_fails_the_group_check",
             t_a_far_write_passes_the_step_and_fails_the_group_check},
            {"a_handler_write_anywhere_fails_the_group_check", t_a_handler_write_anywhere_fails_the_group_check},
            {"a_write_left_in_the_folded_state_is_found_at_the_group_check",
             t_a_write_left_in_the_folded_state_is_found_at_the_group_check})
