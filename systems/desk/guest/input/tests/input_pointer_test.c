#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static bench_trace pointer_trace;

typedef struct pointer_summary {
    uint32_t moves;
    uint32_t presses;
    uint32_t releases;
    uint32_t last_x;
    uint32_t last_y;
    uint32_t first_delay;
    bool varied_delay;
} pointer_summary;

static void check_pointer_move(ctest_t *test, const bench_record *item, pointer_summary *sum) {
    guest_input_pointer_move move;
    memcpy(&move, item->bytes, sizeof move);
    CHECK(test, move.pos_x < 1280 && move.pos_y < 800);
    CHECK(test, move.delay_us >= 4000 && move.delay_us <= 18000);
    if (sum->moves == 0) sum->first_delay = move.delay_us;
    else if (move.delay_us != sum->first_delay) sum->varied_delay = true;
    sum->last_x = move.pos_x;
    sum->last_y = move.pos_y;
    sum->moves += 1u;
}

static void check_pointer_button(ctest_t *test, const bench_record *item, pointer_summary *sum) {
    guest_input_button button;
    memcpy(&button, item->bytes, sizeof button);
    CHECK_EQ_U64(test, button.button, 1);
    CHECK(test, button.delay_us >= 25000 && button.delay_us <= 90000);
    if (button.pressed == 1) sum->presses += 1u;
    else sum->releases += 1u;
}

static void check_pointer_item(ctest_t *test, const bench_record *item, pointer_summary *sum) {
    if (item->kind == GUEST_INPUT_POINTER_MOVE) check_pointer_move(test, item, sum);
    else if (item->kind == GUEST_INPUT_BUTTON) check_pointer_button(test, item, sum);
}

static void t_pointer_moves_along_bounded_path_then_clicks(ctest_t *test) {
    pointer_summary sum = {0};
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(42), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(900, 600, 1, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&pointer_trace));
    for (uint32_t index = 0; index < pointer_trace.count; index++) {
        check_pointer_item(test, &pointer_trace.items[index], &sum);
    }
    CHECK(test, sum.moves >= 2 && sum.moves <= 16);
    CHECK(test, sum.varied_delay);
    CHECK_EQ_U64(test, sum.last_x, 900);
    CHECK_EQ_U64(test, sum.last_y, 600);
    CHECK_EQ_U64(test, sum.presses, 1);
    CHECK_EQ_U64(test, sum.releases, 1);
}

static void t_pointer_starts_from_last_known_position(ctest_t *test) {
    guest_input_pointer_move move;
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(99), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(500, 400, 1, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&pointer_trace));
    CHECK_EQ_U64(test, bench_state()->last_x, 500);
    CHECK_EQ_U64(test, bench_state()->last_y, 400);
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK_EQ_I64(test, bench_click(540, 420, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
    memcpy(&move, bench_out_payload(0), sizeof move);
    CHECK(test, move.pos_x >= 500 && move.pos_x <= 540);
    CHECK(test, move.pos_y >= 400 && move.pos_y <= 440);
    CHECK(test, bench_drain_sent(&pointer_trace));
    CHECK_EQ_U64(test, bench_state()->last_x, 540);
    CHECK_EQ_U64(test, bench_state()->last_y, 420);
}

static void t_pointer_refuses_missing_frame_and_out_of_bounds(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_click(10, 10, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(6));
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(1280, 10, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(7));
    CHECK_EQ_I64(test, bench_click(10, 800, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(7));
    CHECK_EQ_I64(test, bench_click(10, 10, 4, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(4));
}

static void t_second_intent_while_busy_is_refused(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(7), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(300, 300, 1, 0), EVTEST_OK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_click(400, 400, 1, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(1));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(1));
    CHECK_EQ_I64(test, bench_type((const unsigned char *)"a", 1), EVTEST_OK);
    CHECK(test, bench_out_refused(1));
    CHECK_EQ_I64(test, bench_sent(active_req), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 1);
    CHECK(test, bench_drain_sent(NULL));
}

static void t_driver_failure_ends_intent_and_emits_nothing_further(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(11), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(500, 500, 1, 0), EVTEST_OK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_failed(active_req, 55), EVTEST_OK);
    CHECK(test, bench_out_refused(8));
    CHECK_EQ_U64(test, bench_state()->active_kind, 0);
    CHECK_EQ_I64(test, bench_sent(active_req), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_click(200, 200, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_POINTER_MOVE);
}

static void t_pointer_curve_limits_pinned(ctest_t *test) {
    uint32_t moves = 0;
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(4000, 4000), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(12345), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(3999, 3999, 1, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&pointer_trace));
    for (uint32_t index = 0; index < pointer_trace.count; index++) {
        if (pointer_trace.items[index].kind == GUEST_INPUT_POINTER_MOVE) moves += 1u;
    }
    CHECK_EQ_U64(test, moves, 16);
    CHECK_EQ_U64(test, INPUT_PATH_MAX_POINTS, 16);
    CHECK_EQ_U64(test, INPUT_SITES_MAX, 32);
    CHECK_EQ_U64(test, INPUT_QUEUE_MAX, 20);
}

static void t_input_move_moves_without_button(ctest_t *test) {
    pointer_summary sum = {0};
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_seed(42), EVTEST_OK);
    CHECK_EQ_I64(test, bench_move(900, 600, 3), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->active_kind, 4);
    CHECK(test, bench_drain_sent(&pointer_trace));
    for (uint32_t index = 0; index < pointer_trace.count; index++) {
        if (index + 1u == pointer_trace.count) {
            CHECK_EQ_U64(test, pointer_trace.items[index].kind, 4128);
        } else {
            CHECK_EQ_U64(test, pointer_trace.items[index].kind, GUEST_INPUT_POINTER_MOVE);
            check_pointer_move(test, &pointer_trace.items[index], &sum);
        }
    }
    CHECK(test, sum.moves >= 2 && sum.moves <= 16);
    CHECK(test, sum.varied_delay);
    CHECK_EQ_U64(test, sum.last_x, 900);
    CHECK_EQ_U64(test, sum.last_y, 600);
    CHECK_EQ_U64(test, bench_state()->last_x, 900);
    CHECK_EQ_U64(test, bench_state()->last_y, 600);
    CHECK_EQ_U64(test, sum.presses, 0);
    CHECK_EQ_U64(test, sum.releases, 0);
}

static void t_input_move_refuses_frame_bounds_busy_and_failure(ctest_t *test) {
    uint64_t active_req;
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_move(10, 10, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(6));
    CHECK_EQ_I64(test, bench_set_frame(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, bench_move(1280, 10, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(7));
    CHECK_EQ_I64(test, bench_move(10, 800, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(7));
    CHECK_EQ_I64(test, bench_move(300, 300, 1), EVTEST_OK);
    active_req = bench_last_req_id();
    CHECK_EQ_I64(test, bench_move(400, 400, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(1));
    CHECK_EQ_I64(test, bench_failed(active_req, 55), EVTEST_OK);
    CHECK(test, bench_out_refused(8));
    CHECK_EQ_U64(test, bench_state()->active_kind, 0);
}

static void t_input_done_emitted_only_on_final_sent(ctest_t *test) {
    uint32_t done_count = 0u;
    uint32_t key_count = 0u;
    memset(&pointer_trace, 0, sizeof pointer_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_seed(55), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type((const unsigned char *)"abc", 3), EVTEST_OK);
    CHECK(test, bench_drain_sent(&pointer_trace));
    for (uint32_t index = 0; index < pointer_trace.count; index++) {
        if (pointer_trace.items[index].kind == GUEST_INPUT_KEY) key_count += 1u;
        if (pointer_trace.items[index].kind == GUEST_INPUT_DONE) {
            CHECK_EQ_U64(test, index, pointer_trace.count - 1u);
            done_count += 1u;
        }
    }
    CHECK_EQ_U64(test, key_count, 6);
    CHECK_EQ_U64(test, done_count, 1);
}

CTEST_SUITE("input_pointer",
            {"pointer_moves_along_bounded_path_then_clicks", t_pointer_moves_along_bounded_path_then_clicks},
            {"pointer_starts_from_last_known_position", t_pointer_starts_from_last_known_position},
            {"pointer_refuses_missing_frame_and_out_of_bounds", t_pointer_refuses_missing_frame_and_out_of_bounds},
            {"second_intent_while_busy_is_refused", t_second_intent_while_busy_is_refused},
            {"driver_failure_ends_intent_and_emits_nothing_further",
             t_driver_failure_ends_intent_and_emits_nothing_further},
            {"pointer_curve_limits_pinned", t_pointer_curve_limits_pinned},
            {"input_move_moves_without_button", t_input_move_moves_without_button},
            {"input_move_refuses_frame_bounds_busy_and_failure",
             t_input_move_refuses_frame_bounds_busy_and_failure},
            {"input_done_emitted_only_on_final_sent", t_input_done_emitted_only_on_final_sent})
