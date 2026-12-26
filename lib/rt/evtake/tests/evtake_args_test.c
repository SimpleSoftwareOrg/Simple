#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

static evtake_kit kit;
static evtake_snapshot before;
static evtake_snapshot stored_snap;
static evplan empty_plan;
static _Alignas(8) unsigned char sample[EVTAKE_KIT_AREA_BYTES];

static uint32_t setup_sample(void) {
    uint32_t len = evtake_kit_make_sample(&kit, sample, sizeof sample);
    evtake_kit_save(&kit, &before);
    return len;
}

static evtake_rc take_expect_refused(uint32_t len, evtake_rc expected) {
    evtake_rc result = evtake_kit_take(&kit, sample, len, &kit.report);
    return result == expected && kit.report.result == expected && evtake_kit_same(&kit, &before) &&
                   evtake_kit_guards_hold(&kit)
               ? result
               : EVTAKE_OK;
}

static bool null_arg_matrix_holds(uint32_t len) {
    evtake_args bad_args = {NULL, &kit.input, sample, len, &kit.area};
    if (evtake_take(NULL, &kit.report) != EVTAKE_ARG) return false;
    if (evtake_take(&bad_args, &kit.report) != EVTAKE_ARG) return false;
    bad_args = (evtake_args){&empty_plan, &kit.input, sample, len, &kit.area};
    if (evtake_take(&bad_args, &kit.report) != EVTAKE_ARG) return false;
    bad_args = (evtake_args){&kit.plan, NULL, sample, len, &kit.area};
    if (evtake_take(&bad_args, &kit.report) != EVTAKE_ARG) return false;
    bad_args = (evtake_args){&kit.plan, &kit.input, NULL, len, &kit.area};
    if (evtake_take(&bad_args, &kit.report) != EVTAKE_ARG) return false;
    bad_args = (evtake_args){&kit.plan, &kit.input, sample, len, NULL};
    return evtake_take(&bad_args, &kit.report) == EVTAKE_ARG;
}

static void t_null_and_unbuilt_arguments_are_refused(ctest_t *test) {
    uint32_t len = setup_sample();
    memset(&empty_plan, 0, sizeof empty_plan);
    CHECK(test, len > 0);
    CHECK(test, null_arg_matrix_holds(len));
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, strcmp(evtake_result_name(EVTAKE_ARG), "argument") == 0);
    CHECK(test, strcmp(evtake_result_name((evtake_rc)999), "unknown-result") == 0);
}

static void t_bad_system_and_seq_are_refused(ctest_t *test) {
    uint32_t len = setup_sample();
    uint64_t saved_seq = kit.input.head.seq;
    kit.input.system = 2;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.system = EVTAKE_FRONT;
    kit.input.head.seq = 0;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.head.seq = UINT64_MAX - EV_MAX_STEP_BYTES + 1u;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.head.seq = saved_seq;
    kit.input.head.reserved = 1;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.head.reserved = 0;
    kit.input.head.len = EV_MAX_PAYLOAD_BYTES;
    CHECK(test, take_expect_refused(len, EVTAKE_INPUT_INVALID) == EVTAKE_INPUT_INVALID);
    kit.input.head.len = EV_MAX_PAYLOAD_BYTES + 1u;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
}

static void t_bad_origin_and_payload_null_are_refused(ctest_t *test) {
    uint32_t len = setup_sample();
    rawfile_origin bad_zero = {.system = 0, .seq = 1, .offset = 64, .crc = 0};
    rawfile_origin bad_self = {.system = EVTAKE_FRONT + 1u, .seq = 1, .offset = 64, .crc = 0};
    kit.input.origin = &bad_zero;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.origin = &bad_self;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
    kit.input.origin = NULL;
    kit.input.payload = NULL;
    CHECK(test, take_expect_refused(len, EVTAKE_ARG) == EVTAKE_ARG);
}

static void t_area_bounds_and_unaligned_bytes(ctest_t *test) {
    uint32_t len = setup_sample();
    evstep_area saved_area = kit.area;
    CHECK(test, evtake_kit_take(&kit, sample + 1, len, &kit.report) == EVTAKE_FRAMING);
    kit.area.bytes = NULL;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_ARG);
    kit.area = saved_area;
    kit.area.used = 4;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_ARG);
    kit.area = saved_area;
    kit.area.used = kit.area.cap + 8;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_ARG);
    kit.area = saved_area;
    CHECK(test, evtake_kit_same(&kit, &before));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_more_bytes_than_any_step_are_refused(ctest_t *test) {
    CHECK(test, setup_sample() > 0);
    CHECK(test, take_expect_refused(EV_MAX_STEP_BYTES, EVTAKE_BOUND) == EVTAKE_BOUND);
    CHECK(test, take_expect_refused(EV_MAX_STEP_BYTES + 1u, EVTAKE_ARG) == EVTAKE_ARG);
    CHECK(test, kit.report.record == EVTAKE_NO_RECORD);
}

static void t_a_routed_refusal_is_an_input(ctest_t *test) {
    uint32_t len;
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_refusal(&kit, 5);
    evtake_kit_save(&kit, &before);
    CHECK(test, evtake_kit_run(&kit) == EVSTEP_DONE);
    len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, len);
    evtake_kit_save(&kit, &stored_snap);
    CHECK(test, stored_snap.book.refusals == before.book.refusals + 1u);
    evtake_kit_restore(&kit, &before);
    kit.input.origin = NULL;
    CHECK(test, take_expect_refused(len, EVTAKE_NOT_INPUT) == EVTAKE_NOT_INPUT);
    kit.input.origin = &kit.origin;
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, evtake_kit_same(&kit, &stored_snap));
    CHECK(test, evtake_kit_guards_hold(&kit));
}

static void t_non_input_kind_is_refused(ctest_t *test) {
    uint32_t len = setup_sample();
    kit.input.head.kind = EVTAKE_DESK_REPLY;
    CHECK(test, take_expect_refused(len, EVTAKE_NOT_INPUT) == EVTAKE_NOT_INPUT);
    CHECK(test, kit.report.record == EVTAKE_NO_RECORD);
    kit.input.head.kind = EVTAKE_DESK_UNUSED;
    CHECK(test, take_expect_refused(len, EVTAKE_NOT_INPUT) == EVTAKE_NOT_INPUT);
    kit.input.head.kind = 0x7FFF;
    CHECK(test, take_expect_refused(len, EVTAKE_NOT_INPUT) == EVTAKE_NOT_INPUT);
    kit.origin = (rawfile_origin){.system = EVTAKE_TALLY + 1u, .seq = 5, .offset = 64, .crc = 0};
    kit.input.origin = &kit.origin;
    kit.input.head.kind = EVTAKE_DESK_ASK;
    CHECK(test, take_expect_refused(len, EVTAKE_NOT_INPUT) == EVTAKE_NOT_INPUT);
}

static void t_invalid_input_payload_and_stored_flag(ctest_t *test) {
    uint32_t len;
    evtake_desk_ask bad_ask = {.key = 77, .amount = 15, .mode = 99, .note_bytes = 5};
    unsigned char tail[5] = {'h', 'e', 'l', 'l', 'o'};
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_ask(&kit, &bad_ask, tail);
    evtake_kit_save(&kit, &before);
    kit.input.stored = true;
    CHECK(test, evtake_kit_run(&kit) == EVSTEP_DONE);
    len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, len);
    evtake_kit_restore(&kit, &before);
    kit.input.stored = false;
    CHECK(test, take_expect_refused(len, EVTAKE_INPUT_INVALID) == EVTAKE_INPUT_INVALID);
    CHECK(test, kit.report.record == EVTAKE_NO_RECORD);
    kit.input.stored = true;
    CHECK(test, evtake_kit_take(&kit, sample, len, NULL) == EVTAKE_OK);
    evtake_kit_save(&kit, &stored_snap);
    CHECK(test, stored_snap.used == len);
    bad_ask.note_bytes = 4;
    evtake_kit_ask(&kit, &bad_ask, tail);
    kit.input.head.len = sizeof bad_ask + 5u;
    kit.input.stored = true;
    evtake_kit_save(&kit, &before);
    CHECK(test, take_expect_refused(len, EVTAKE_INPUT_INVALID) == EVTAKE_INPUT_INVALID);
}

static void t_max_valid_seq_is_accepted(ctest_t *test) {
    uint32_t len;
    evtake_desk_ask ask = {.key = 1, .amount = 2, .mode = EVTAKE_ASK_BOTH, .note_bytes = 0};
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_ask(&kit, &ask, NULL);
    kit.input.head.seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK(test, evtake_kit_run(&kit) == EVSTEP_DONE);
    len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, len);
    evplan_clear_states(&kit.plan, EVTAKE_FRONT);
    evplan_clear_states(&kit.plan, EVTAKE_TALLY);
    evtake_kit_reset_area(&kit);
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    CHECK(test, kit.report.next_seq == kit.input.head.seq + 3u);
    CHECK(test, kit.report.records == 3u);
    CHECK(test, kit.report.bytes == len);
    CHECK(test, kit.report.start == 0);
}

static bool overlap_states_match(const evtake_snapshot *expected, uint32_t dst_off, uint32_t len) {
    bool book_ok = memcmp(evtake_book_state(), &expected->book, sizeof expected->book) == 0;
    bool totals_ok = memcmp(evtake_totals_state(), &expected->totals, sizeof expected->totals) == 0;
    bool area_ok = memcmp(kit.area.bytes + dst_off, sample, len) == 0;
    return book_ok && totals_ok && area_ok && evtake_kit_guards_hold(&kit);
}

static bool overlap_case_holds(const evtake_snapshot *expected, uint32_t src_off, uint32_t dst_off, uint32_t len) {
    evtake_rc result;
    evtake_kit_restore(&kit, &before);
    memcpy(kit.area.bytes + src_off, sample, len);
    kit.area.used = dst_off;
    result = evtake_kit_take(&kit, kit.area.bytes + src_off, len, &kit.report);
    if (result != EVTAKE_OK) return false;
    if (kit.report.start != dst_off || kit.report.bytes != len || kit.area.used != dst_off + len) return false;
    return overlap_states_match(expected, dst_off, len);
}

static void t_overlapping_buffers_are_accepted(ctest_t *test) {
    uint32_t len = setup_sample();
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
    evtake_kit_save(&kit, &stored_snap);
    CHECK(test, overlap_case_holds(&stored_snap, 0, 8, len));
    CHECK(test, overlap_case_holds(&stored_snap, 8, 0, len));
}

CTEST_SUITE("evtake_args",
            {"null_and_unbuilt_arguments_are_refused", t_null_and_unbuilt_arguments_are_refused},
            {"bad_system_and_seq_are_refused", t_bad_system_and_seq_are_refused},
            {"bad_origin_and_payload_null_are_refused", t_bad_origin_and_payload_null_are_refused},
            {"area_bounds_and_unaligned_bytes", t_area_bounds_and_unaligned_bytes},
            {"overlapping_buffers_are_accepted", t_overlapping_buffers_are_accepted},
            {"more_bytes_than_any_step_are_refused", t_more_bytes_than_any_step_are_refused},
            {"a_routed_refusal_is_an_input", t_a_routed_refusal_is_an_input},
            {"non_input_kind_is_refused", t_non_input_kind_is_refused},
            {"invalid_input_payload_and_stored_flag", t_invalid_input_payload_and_stored_flag},
            {"max_valid_seq_is_accepted", t_max_valid_seq_is_accepted})
