#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

enum { FOLDED_SEQ = 99, STEPS_IN_A_ROW = 4, FLIP = 0x01 };

static unsigned char carried_area[KIT_AREA_BYTES];

static lab_kit *opened(void) {
    return evstep_kit_open(&lab_application, EVWIRE_STRICT);
}

static void fold_outside_a_step(lab_kit *kit) {
    probe_go order = {.act = GO_QUIET, .arg = 0, .script_bytes = 0, .reserved = 0};
    ev_head head = {.len = sizeof order, .kind = PROBE_GO, .reserved = 0, .seq = FOLDED_SEQ, .cause = 0,
                    .time_us = kit_time};
    unsigned char payload[sizeof order];
    memcpy(payload, &order, sizeof order);
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, payload);
}

static void t_a_step_leaves_its_states_total_carried(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK(test, !kit->carry.known);
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    CHECK(test, kit->carry.known);
    CHECK(test, kit->carry.total != 0);
}

static void t_a_write_between_steps_is_refused_naming_the_first_call(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    lab_kept_state()->notes ^= FLIP;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->result.reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_U64(test, kit->result.instance, 0);
    CHECK_EQ_U64(test, kit->result.kind, PROBE_GO);
    CHECK_EQ_U64(test, kit->result.at_seq, 41);
    CHECK(test, !kit->carry.known);
}

static void t_a_write_between_steps_without_a_carry_becomes_the_baseline(ctest_t *test) {
    lab_kit *kit = opened();
    kit->engine.carry = NULL;
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    lab_kept_state()->notes ^= FLIP;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
    CHECK(test, !kit->carry.known);
}

static void t_a_write_into_the_own_selector_between_steps_is_refused(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
    lab_seen_state()->reserved ^= FLIP;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->result.reason, EV_REFUSED_STATE_CHANGED);
}

static void t_a_fold_between_steps_with_the_carry_cleared_is_done(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    fold_outside_a_step(kit);
    kit->carry.known = false;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
    CHECK_EQ_U64(test, lab_seen_state()->seqs[lab_seen_state()->count - 2u], FOLDED_SEQ);
}

static void t_a_fold_between_steps_with_the_carry_kept_is_refused(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    fold_outside_a_step(kit);
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->result.reason, EV_REFUSED_STATE_CHANGED);
}

static void t_a_reset_between_steps_clears_the_carry(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    CHECK(test, kit->carry.known);
    evstep_kit_reset(kit);
    CHECK(test, !kit->carry.known);
    CHECK_EQ_U64(test, kit->carry.total, 0);
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    CHECK(test, kit->carry.known);
}

static void t_a_refused_step_leaves_the_carry_unknown(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    CHECK_EQ_I64(test, kit_act(kit, GO_UNDECLARED, 0), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->result.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK(test, !kit->carry.known);
    CHECK_EQ_U64(test, kit->carry.total, 0);
}

static void t_a_step_without_the_check_leaves_the_carry_unknown(ctest_t *test) {
    lab_kit *kit = opened();
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    kit->engine.check_states = false;
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    CHECK(test, !kit->carry.known);
    kit->engine.check_states = true;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
    CHECK(test, kit->carry.known);
}

static void t_a_failed_argument_check_keeps_the_carry(ctest_t *test) {
    lab_kit *kit = opened();
    uint64_t total;
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    total = kit->carry.total;
    kit->input.head.seq = 0;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK(test, kit->carry.known);
    CHECK_EQ_U64(test, kit->carry.total, total);
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
}

static uint32_t steps_in_a_row(lab_kit *kit) {
    uint32_t done = 0;
    for (uint16_t step = 0; step < STEPS_IN_A_ROW; step++) {
        if (kit_act(kit, step % 2u == 0 ? GO_FAN : GO_QUIET, 2) == EVSTEP_DONE) done++;
    }
    return done;
}

static void t_steps_in_a_row_give_the_same_bytes_with_and_without_a_carry(ctest_t *test) {
    lab_kit *kit = opened();
    uint32_t used;
    uint32_t seen;
    CHECK_EQ_U64(test, steps_in_a_row(kit), STEPS_IN_A_ROW);
    CHECK(test, kit->carry.known);
    used = kit->area.used;
    seen = lab_seen_state()->count;
    memcpy(carried_area, kit->area.bytes, sizeof carried_area);
    evstep_kit_reset(kit);
    kit->engine.carry = NULL;
    CHECK_EQ_U64(test, steps_in_a_row(kit), STEPS_IN_A_ROW);
    CHECK_EQ_U64(test, kit->area.used, used);
    CHECK(test, memcmp(carried_area, kit->area.bytes, sizeof carried_area) == 0);
    CHECK_EQ_U64(test, lab_seen_state()->count, seen);
    CHECK(test, seen > STEPS_IN_A_ROW);
}

static void t_a_call_neither_reads_nor_writes_the_carry(ctest_t *test) {
    lab_kit *kit = opened();
    evstep_call_args call = {.system = LAB_SYSTEM, .instance = ACT_INSTANCE, .payload = kit->payload};
    evstep_result result;
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_DONE);
    kit->carry.total ^= FLIP;
    call.head = kit->input.head;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &result), EVSTEP_DONE);
    CHECK(test, kit->carry.known);
    CHECK_EQ_I64(test, kit_act(kit, GO_QUIET, 0), EVSTEP_REFUSED);
}

CTEST_SUITE("evstep_carry", {"a_step_leaves_its_states_total_carried", t_a_step_leaves_its_states_total_carried},
            {"a_write_between_steps_is_refused_naming_the_first_call", t_a_write_between_steps_is_refused_naming_the_first_call},
            {"a_write_between_steps_without_a_carry_becomes_the_baseline", t_a_write_between_steps_without_a_carry_becomes_the_baseline},
            {"a_write_into_the_own_selector_between_steps_is_refused", t_a_write_into_the_own_selector_between_steps_is_refused},
            {"a_fold_between_steps_with_the_carry_cleared_is_done", t_a_fold_between_steps_with_the_carry_cleared_is_done},
            {"a_fold_between_steps_with_the_carry_kept_is_refused", t_a_fold_between_steps_with_the_carry_kept_is_refused},
            {"a_reset_between_steps_clears_the_carry", t_a_reset_between_steps_clears_the_carry},
            {"a_refused_step_leaves_the_carry_unknown", t_a_refused_step_leaves_the_carry_unknown},
            {"a_step_without_the_check_leaves_the_carry_unknown", t_a_step_without_the_check_leaves_the_carry_unknown},
            {"a_failed_argument_check_keeps_the_carry", t_a_failed_argument_check_keeps_the_carry},
            {"steps_in_a_row_give_the_same_bytes_with_and_without_a_carry", t_steps_in_a_row_give_the_same_bytes_with_and_without_a_carry},
            {"a_call_neither_reads_nor_writes_the_carry", t_a_call_neither_reads_nor_writes_the_carry})
