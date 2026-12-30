#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static input_state audit_saved;
static const unsigned char audit_zero_hash[32] = {0};

static void input_audit_driver_expect_cleared(ctest_t *test) {
    const input_state *state = bench_state();
    CHECK_EQ_MEM(test, state->blob_hash, 32, audit_zero_hash, 32);
    CHECK_EQ_U64(test, state->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_U64(test, state->phase, INPUT_PHASE_RUNNING);
    CHECK_EQ_U64(test, state->queue_len, 0);
    CHECK_EQ_U64(test, state->queue_pos, 0);
    CHECK_EQ_U64(test, state->text_bytes, 0);
    CHECK_EQ_U64(test, state->text_pos, 0);
    CHECK_EQ_U64(test, state->text_char_len, 0);
    CHECK_EQ_U64(test, state->blob_key_total, 0);
    CHECK_EQ_U64(test, state->blob_key_index, 0);
    CHECK_EQ_U64(test, state->blob_offset, 0);
    CHECK_EQ_U64(test, state->blob_length, 0);
}

static void input_audit_driver_failure_mid_click_clears_pending(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(900, 600, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, input_bench_sent(bench_last_req_id()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_CLICK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 55), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 55));
    input_audit_driver_expect_cleared(test);
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
    CHECK_EQ_I64(test, bench_move(200, 200, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
}

static void input_audit_driver_failure_mid_type_clears_pending(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type((const unsigned char *)"ab", 2), EVTEST_OK);
    CHECK_EQ_I64(test, input_bench_sent(bench_last_req_id()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_TYPE);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 77), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 77));
    input_audit_driver_expect_cleared(test);
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
    CHECK_EQ_I64(test, bench_type((const unsigned char *)"z", 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
}

static void input_audit_driver_failure_mid_key_clears_pending(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_TAB, 1, 0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, input_bench_sent(bench_last_req_id()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_KEY);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 88), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 88));
    input_audit_driver_expect_cleared(test);
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
}

static void input_audit_driver_failure_mid_blob_clears_pending(ctest_t *test) {
    guest_input_blob_type_wanted event = {0};
    uint64_t active_req;
    event.blob_hash[0] = 1u;
    event.length = 3;
    event.key_events = 4;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
    CHECK_EQ_I64(test, input_bench_sent(bench_last_req_id()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_BLOB_TYPE);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 44), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 44));
    input_audit_driver_expect_cleared(test);
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
    CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_BLOB_KEY);
}

static void input_audit_driver_stale_after_failure_is_dropped(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(900, 600, 1, 0), EVTEST_OK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 55), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 55));
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, input_bench_sent(active_req), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
    CHECK_EQ_I64(test, bench_failed(active_req, 66), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_driver_wrong_request_while_active_dropped(ctest_t *test) {
    uint64_t wrong_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(900, 600, 1, 0), EVTEST_OK);
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    wrong_req = bench_last_req_id() + UINT64_C(1000);
    CHECK_EQ_I64(test, input_bench_sent(wrong_req), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
    CHECK_EQ_I64(test, bench_failed(wrong_req, 99), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_CLICK);
}

static void input_audit_driver_failure_detail_saturates(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(900, 600, 1, 0), EVTEST_OK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, UINT32_MAX), EVTEST_OK);
    CHECK(test, input_audit_single_refused(8, 65535));
    input_audit_driver_expect_cleared(test);
}

CTEST_SUITE("input_audit_driver",
            {"failure_mid_click_clears_pending", input_audit_driver_failure_mid_click_clears_pending},
            {"failure_mid_type_clears_pending", input_audit_driver_failure_mid_type_clears_pending},
            {"failure_mid_key_clears_pending", input_audit_driver_failure_mid_key_clears_pending},
            {"failure_mid_blob_clears_pending", input_audit_driver_failure_mid_blob_clears_pending},
            {"stale_after_failure_is_dropped", input_audit_driver_stale_after_failure_is_dropped},
            {"wrong_request_while_active_dropped", input_audit_driver_wrong_request_while_active_dropped},
            {"failure_detail_saturates", input_audit_driver_failure_detail_saturates})
