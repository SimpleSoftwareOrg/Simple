#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static bench_trace audit_trace;
static input_state audit_saved;

static void input_audit_pointer_refused_unchanged(ctest_t *test, uint16_t reason, uint16_t detail) {
    CHECK(test, input_audit_single_refused(reason, detail));
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_pointer_expect_click_button(ctest_t *test, uint8_t button) {
    uint32_t press_count = 0;
    uint32_t release_count = 0;
    memset(&audit_trace, 0, sizeof audit_trace);
    CHECK_EQ_I64(test, bench_click(200, 200, button, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&audit_trace));
    for (uint32_t index = 0; index < audit_trace.count; index++) {
        guest_input_button item;
        if (audit_trace.items[index].kind != GUEST_INPUT_BUTTON) continue;
        memcpy(&item, audit_trace.items[index].bytes, sizeof item);
        CHECK_EQ_U64(test, item.button, button);
        if (item.pressed == 1) press_count += 1u;
        else release_count += 1u;
    }
    CHECK_EQ_U64(test, press_count, 1);
    CHECK_EQ_U64(test, release_count, 1);
}

static void input_audit_move_bounds_edges(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(17), EVTEST_OK);
    CHECK_EQ_I64(test, bench_move(1279, 799, 3), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_U64(test, bench_state()->last_x, 1279);
    CHECK_EQ_U64(test, bench_state()->last_y, 799);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_move(1280, 799, 3), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 7, 0);
    CHECK_EQ_I64(test, bench_move(1279, 800, 3), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 7, 0);
}

static void input_audit_zero_frame_dimension_refused(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 0), EVTEST_OK);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_move(0, 0, 1), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 6, 0);
    CHECK_EQ_I64(test, bench_set_frame(0, 800), EVTEST_OK);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click(0, 0, 1, 0), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 6, 0);
}

static void input_audit_click_buttons_accepted_and_unknown_refused(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    for (uint8_t button = 1; button <= 3; button++) {
        input_audit_pointer_expect_click_button(test, button);
    }
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_click(10, 10, 0, 0), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 4, 0);
    CHECK_EQ_I64(test, bench_click(10, 10, 4, 0), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 4, 4);
}

static void input_audit_busy_refusals_each_intent(ctest_t *test) {
    guest_input_blob_type_wanted blob = {0};
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(17), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(200, 200, 1, 0), EVTEST_OK);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, bench_move(300, 300, 1), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
    CHECK_EQ_I64(test, bench_click(300, 300, 1, 0), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
    CHECK_EQ_I64(test, bench_type((const unsigned char *)"a", 1), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 0), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
    CHECK_EQ_I64(test, input_audit_blob_type(&blob), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
    CHECK_EQ_I64(test, bench_start_run(2, 10), EVTEST_OK);
    input_audit_pointer_refused_unchanged(test, 1, 1);
}

CTEST_SUITE("input_audit_pointer",
            {"move_bounds_edges", input_audit_move_bounds_edges},
            {"zero_frame_dimension_refused", input_audit_zero_frame_dimension_refused},
            {"click_buttons_accepted_and_unknown_refused", input_audit_click_buttons_accepted_and_unknown_refused},
            {"busy_refusals_each_intent", input_audit_busy_refusals_each_intent})
