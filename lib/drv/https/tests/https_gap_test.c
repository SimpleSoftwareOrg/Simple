#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"
#include "lib/drv/loop/drvloop.h"

enum {
    CALL_MS = 500,
    START_BY_LIMIT_MS = 5000,
    TURN_LIMIT = 64,
    REQ_MODE_SOCKET = 0,
    REQ_MODE_PAGE = 1,
    REQ_MODE_FLOOD = 2,
    CALLS_KEPT = HTTPS_QUEUE
};

typedef struct gap_calls {
    uint32_t count;
    uint32_t in_flight;
    uint32_t max_in_flight;
    uint32_t turn_of[CALLS_KEPT];
    uint64_t ms_of[CALLS_KEPT];
    uint32_t arrive_on;
    uint32_t current_turn;
} gap_calls;

typedef struct fake_req {
    uint8_t mode;
    bool arrived;
    uint8_t phase;
    uint8_t reserved;
    uint32_t accept_turn;
    uint32_t read_turn;
    uint32_t left_turn;
    uint64_t left_ms;
    uint32_t served;
    bool buffered;
} fake_req;

typedef struct gap_track {
    uint64_t answer_seqs[CALLS_KEPT];
    uint8_t answer_outcomes[CALLS_KEPT];
    uint8_t answer_exchanged[CALLS_KEPT];
    uint32_t answer_count;
    uint32_t chain_left;
    uint64_t chain_seq;
    bool chain_failed;
    uint32_t observed_turn;
} gap_track;

static gap_calls calls;
static fake_req req;
static gap_track track;
static drvloop loop;
static drv loop_drivers[2];
static drv_binding loop_bindings[2];

static uint64_t clock_now(void) {
    return simclock_port(&https_fx_clock).ops->now_ms(&https_fx_clock);
}

static https_outcome gap_exchange(void *context, const https_exchange *exchange, https_reply *reply) {
    (void)context;
    (void)exchange;
    calls.in_flight++;
    if (calls.in_flight > calls.max_in_flight) calls.max_in_flight = calls.in_flight;
    if (calls.count < CALLS_KEPT) {
        calls.turn_of[calls.count] = calls.current_turn;
        calls.ms_of[calls.count] = clock_now();
    }
    calls.count++;
    if (calls.arrive_on != 0 && calls.count == calls.arrive_on) req.arrived = true;
    simclock_advance(&https_fx_clock, CALL_MS);
    calls.in_flight--;
    reply->status = 204;
    reply->exchanged = 1;
    reply->retry_after_s = 0;
    reply->body_len = 0;
    return HTTPS_ANSWERED;
}

static const https_transport_ops gap_transport_ops = {.exchange = gap_exchange};

static bool req_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t req_idle(const void *self) {
    (void)self;
    return UINT32_MAX;
}

static bool req_busy(const void *self) {
    (void)self;
    return false;
}

static void step_socket(const drv_turn *turn) {
    if (req.phase == 0 && req.arrived && turn->accept) {
        req.phase = 1;
        req.accept_turn = track.observed_turn;
        req.read_turn = track.observed_turn;
    } else if (req.phase == 1) {
        req.phase = 2;
        req.left_turn = track.observed_turn;
        req.left_ms = clock_now();
        req.served++;
    }
}

static void step_page(const drv_turn *turn) {
    if (req.phase == 0 && req.arrived && turn->accept) {
        req.phase = 1;
        req.accept_turn = track.observed_turn;
    } else if (req.phase == 1 && turn->accept) {
        req.phase = 2;
        req.read_turn = track.observed_turn;
    } else if (req.phase == 2) {
        req.phase = 3;
        req.left_turn = track.observed_turn;
        req.left_ms = clock_now();
        req.served++;
    }
}

static void step_flood(const drv_turn *turn) {
    if (req.buffered) {
        req.buffered = false;
        req.served++;
    }
    if (turn->accept) req.buffered = true;
}

static void req_turn(void *self, const drv_turn *turn) {
    (void)self;
    if (turn == NULL) return;
    if (req.mode == REQ_MODE_SOCKET) step_socket(turn);
    else if (req.mode == REQ_MODE_PAGE) step_page(turn);
    else step_flood(turn);
}

static const drv_ops req_ops = {.take = req_take, .idle_ms = req_idle, .turn = req_turn, .busy = req_busy};

static void record_answer(uint8_t subsystem, const unsigned char *payload, uint32_t len) {
    outcall_answered fixed;
    (void)subsystem;
    if (len < OUTCALL_ANSWERED_BYTES || track.answer_count >= CALLS_KEPT) return;
    memcpy(&fixed, payload, sizeof fixed);
    track.answer_seqs[track.answer_count] = fixed.go_seq;
    track.answer_outcomes[track.answer_count] = fixed.outcome;
    track.answer_exchanged[track.answer_count] = fixed.exchanged;
    track.answer_count++;
}

static void chain_answer(uint8_t subsystem, const unsigned char *payload, uint32_t len) {
    record_answer(subsystem, payload, len);
    if (track.chain_left > 0) {
        fx_call call = fx_get("alpha.example", track.chain_seq++);
        track.chain_left--;
        if (!fx_take(FIRST_REQUEST, &call, false)) track.chain_failed = true;
    }
}

static const fx_answer_ops record_ops = {.seen = record_answer};
static const fx_answer_ops chain_ops = {.seen = chain_answer};

static bool setup_loop(uint8_t mode, uint32_t arrive_on) {
    drvloop_config config;
    memset(&calls, 0, sizeof calls);
    memset(&req, 0, sizeof req);
    memset(&track, 0, sizeof track);
    memset(&loop, 0, sizeof loop);
    calls.arrive_on = arrive_on;
    req.mode = mode;
    fx_on_answer = &record_ops;
    fx_transport_set((https_transport){.context = NULL, .ops = &gap_transport_ops});
    if (!https_fx_start()) return false;
    loop_drivers[0] = https_fx_port();
    loop_drivers[1] = (drv){.self = &req, .ops = &req_ops};
    loop_bindings[0] = (drv_binding){.system = DESK, .kind = FIRST_ANSWERED, .driver = 0};
    loop_bindings[1] = (drv_binding){.system = DESK, .kind = SECOND_ANSWERED, .driver = 0};
    config = (drvloop_config){.host = &https_fx_host, .mono = simclock_port(&https_fx_clock),
                              .drivers = loop_drivers, .bindings = loop_bindings,
                              .driver_count = 2, .binding_count = 2};
    return drvloop_init(&loop, &config);
}

static bool enqueue_calls(uint32_t count, uint64_t first_seq) {
    for (uint32_t index = 0; index < count; index++) {
        fx_call call = fx_get("alpha.example", first_seq + index);
        if (!fx_take(FIRST_REQUEST, &call, false)) return false;
    }
    return true;
}

static bool run_turn(void) {
    calls.current_turn = track.observed_turn;
    if (drvloop_turn(&loop) != DRVLOOP_OK) return false;
    track.observed_turn++;
    return true;
}

static bool run_until_calls(uint32_t want) {
    for (uint32_t step = 0; step < TURN_LIMIT && calls.count < want; step++) {
        if (!run_turn()) return false;
    }
    return calls.count == want;
}

static void check_left_before_second(ctest_t *test, uint8_t want_phase) {
    CHECK_EQ_U64(test, req.phase, want_phase);
    CHECK(test, req.read_turn < calls.turn_of[1]);
    CHECK(test, req.left_turn < calls.turn_of[1]);
    CHECK_EQ_U64(test, req.left_ms - calls.ms_of[0], CALL_MS);
}

static void t_three_calls_let_a_request_leave_before_the_second(ctest_t *test) {
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 1));
    CHECK(test, enqueue_calls(3, 1));
    CHECK(test, run_until_calls(3));
    check_left_before_second(test, 2);
}

static void t_a_chain_of_calls_lets_a_request_leave_before_the_second(ctest_t *test) {
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 1));
    fx_on_answer = &chain_ops;
    track.chain_left = 2;
    track.chain_seq = 2;
    CHECK(test, enqueue_calls(1, 1));
    CHECK(test, run_until_calls(3));
    CHECK(test, !track.chain_failed);
    CHECK_EQ_U64(test, track.answer_count, 3);
    check_left_before_second(test, 2);
}

static void t_a_three_turn_page_leaves_before_the_second_call(ctest_t *test) {
    CHECK(test, setup_loop(REQ_MODE_PAGE, 1));
    CHECK(test, enqueue_calls(3, 1));
    CHECK(test, run_until_calls(3));
    check_left_before_second(test, 3);
}

static void check_rests_calm(ctest_t *test, drv port, bool want) {
    CHECK(test, port.ops->rests(port.self) == want);
    CHECK(test, port.ops->calm(port.self) == want);
}

static void check_loop_rests_calm(ctest_t *test, drv port, bool want) {
    check_rests_calm(test, port, want);
    CHECK(test, drvloop_rests(&loop) == want);
    CHECK(test, drvloop_calm(&loop) == want);
}

static void check_active_turn(ctest_t *test, drv port, bool *saw_non_busy) {
    if (fx_driver.count == 0) return;
    CHECK_EQ_U64(test, drvloop_wait_ms(&loop), 0);
    check_loop_rests_calm(test, port, false);
    if (!port.ops->busy(port.self)) *saw_non_busy = true;
}

static void run_active_turns(ctest_t *test, drv port, bool *saw_non_busy) {
    for (uint32_t step = 0; step < TURN_LIMIT && fx_driver.count > 0; step++) {
        CHECK(test, run_turn());
        check_active_turn(test, port, saw_non_busy);
    }
}

static void check_settled_loop(ctest_t *test, drv port) {
    CHECK_EQ_U64(test, calls.count, 3);
    check_loop_rests_calm(test, port, true);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
}

static void t_gap_turns_do_not_sleep_and_are_not_calm_or_resting(ctest_t *test) {
    drv port;
    bool saw_non_busy = false;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 1));
    port = https_fx_port();
    CHECK(test, port.ops->rests != NULL);
    CHECK(test, port.ops->calm != NULL);
    CHECK(test, enqueue_calls(3, 1));
    run_active_turns(test, port, &saw_non_busy);
    CHECK(test, saw_non_busy);
    check_settled_loop(test, port);
}

static void t_a_flood_still_starts_queued_calls_before_start_by(ctest_t *test) {
    uint64_t taken_ms;
    CHECK(test, setup_loop(REQ_MODE_FLOOD, 0));
    taken_ms = clock_now();
    CHECK(test, enqueue_calls(HTTPS_QUEUE, 10));
    CHECK(test, run_until_calls(HTTPS_QUEUE));
    for (uint32_t index = 0; index < HTTPS_QUEUE; index++) {
        CHECK(test, calls.ms_of[index] - taken_ms < START_BY_LIMIT_MS);
        CHECK_EQ_U64(test, track.answer_outcomes[index], HTTPS_ANSWERED);
        CHECK_EQ_U64(test, track.answer_exchanged[index], 1);
    }
    CHECK(test, req.served > 0);
}

static void check_queue_order_answers(ctest_t *test) {
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, track.answer_seqs[index], 20u + index);
        CHECK_EQ_U64(test, track.answer_outcomes[index], HTTPS_ANSWERED);
        if (index > 0) CHECK(test, calls.turn_of[index] > calls.turn_of[index - 1u]);
    }
}

static void t_one_call_at_a_time_in_queue_order(ctest_t *test) {
    uint32_t previous = 0;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 1));
    CHECK(test, enqueue_calls(4, 20));
    for (uint32_t step = 0; step < TURN_LIMIT && calls.count < 4; step++) {
        CHECK(test, run_turn());
        CHECK(test, calls.count <= previous + 1u);
        previous = calls.count;
    }
    CHECK_EQ_U64(test, calls.count, 4);
    CHECK_EQ_U64(test, calls.max_in_flight, 1);
    check_queue_order_answers(test);
}

static bool turn_until_holding(void) {
    for (uint32_t index = 0; index < FX_INBOX_INPUTS + 2u; index++) {
        https_fx_turn();
        if (drv_inlet_holding(&fx_driver.inlet)) return true;
        for (uint32_t gap = 0; gap < 4 && !drv_inlet_holding(&fx_driver.inlet); gap++) https_fx_turn();
        if (drv_inlet_holding(&fx_driver.inlet)) return true;
    }
    return false;
}

static void t_held_answer_stays_busy_and_holds_gap(ctest_t *test) {
    drv port;
    uint32_t held_calls;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 0));
    port = https_fx_port();
    CHECK(test, enqueue_calls(FX_INBOX_INPUTS + 2u, 30));
    CHECK(test, turn_until_holding());
    CHECK(test, port.ops->busy(port.self));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0);
    check_rests_calm(test, port, false);
    held_calls = calls.count;
    https_fx_turn();
    CHECK_EQ_U64(test, calls.count, held_calls);
    CHECK(test, https_fx_run());
    CHECK(test, run_until_calls(FX_INBOX_INPUTS + 2u));
}

static void check_indoors_held(ctest_t *test, drv port) {
    for (uint32_t step = 0; step < 6; step++) {
        CHECK(test, run_turn());
        CHECK_EQ_U64(test, calls.count, 1);
        CHECK(test, port.ops->busy(port.self));
        check_rests_calm(test, port, false);
        CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
    }
}

static void t_indoors_still_holds_every_call_back(ctest_t *test) {
    drv port;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 0));
    port = https_fx_port();
    CHECK(test, enqueue_calls(2, 40));
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 1);
    drvloop_indoors(&loop, true);
    check_indoors_held(test, port);
    drvloop_indoors(&loop, false);
    CHECK(test, run_until_calls(2));
}

static void check_idle_empty(ctest_t *test, drv port) {
    CHECK(test, !port.ops->busy(port.self));
    check_rests_calm(test, port, true);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
}

static void check_leftover_gap_turns(ctest_t *test, drv port) {
    CHECK(test, !port.ops->busy(port.self));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0);
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 1);
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 1);
    CHECK(test, port.ops->busy(port.self));
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 2);
}

static void t_empty_queue_changes_nothing(ctest_t *test) {
    drv port;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 0));
    port = https_fx_port();
    check_idle_empty(test, port);
    CHECK(test, enqueue_calls(1, 50));
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 1);
    check_idle_empty(test, port);
    CHECK(test, enqueue_calls(1, 51));
    check_leftover_gap_turns(test, port);
}

static void t_a_refused_call_without_exchange_needs_no_gap(ctest_t *test) {
    static unsigned char bad[FX_PAYLOAD_BYTES];
    fx_call call;
    uint32_t len;
    drv port;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 0));
    port = https_fx_port();
    call = fx_get("alpha.example", 52);
    len = https_fx_request(&call, bad);
    bad[len] = 'x';
    CHECK(test, fx_take_bytes(FIRST_REQUEST, bad, len + 1u, false));
    CHECK(test, enqueue_calls(1, 53));
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 0);
    CHECK_EQ_U64(test, track.answer_outcomes[0], HTTPS_NO_SECRET);
    CHECK(test, port.ops->busy(port.self));
    CHECK(test, run_turn());
    CHECK_EQ_U64(test, calls.count, 1);
}

static _Alignas(8) unsigned char replay_memory[1024 * 1024];
static _Alignas(8) unsigned char replay_scratch[64];
static evplan_kind replay_kinds[32];
static evplan_ref replay_refs[32];
static evplan_instance replay_instances[4];
static evhost replay_host;
static evhost_config replay_config;
static rawfile_guard replay_guard;

static evhost_rc replay_open(evhost_report *report) {
    memset(&replay_guard, 0, sizeof replay_guard);
    replay_config = https_fx_host.config;
    replay_config.memory = (evhost_memory){.bytes = replay_memory, .size = sizeof replay_memory};
    replay_config.scratch = replay_scratch;
    replay_config.scratch_bytes = sizeof replay_scratch;
    replay_config.tables = (evplan_tables){replay_kinds, 32, replay_refs, 32, replay_instances, 4};
    replay_config.guard = &replay_guard;
    evhost_close(&https_fx_host);
    fx_books_reset();
    track.answer_count = 0;
    memset(&replay_host, 0, sizeof replay_host);
    memset(report, 0, sizeof *report);
    return evhost_open(&replay_host, &replay_config, report);
}

static void check_replay_answers(ctest_t *test) {
    CHECK_EQ_U64(test, track.answer_count, 3);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, track.answer_seqs[index], 60u + index);
        CHECK_EQ_U64(test, track.answer_outcomes[index], HTTPS_ANSWERED);
        CHECK_EQ_U64(test, track.answer_exchanged[index], 1);
    }
}

static void t_replay_gives_the_same_end(ctest_t *test) {
    uint64_t expected_answered;
    static fx_payload expected_last;
    evhost_report report;
    CHECK(test, setup_loop(REQ_MODE_SOCKET, 1));
    CHECK(test, enqueue_calls(3, 60));
    CHECK(test, run_until_calls(3));
    CHECK(test, https_fx_run());
    expected_answered = fx_books[FIRST].answered;
    expected_last = fx_books[FIRST].last;
    CHECK_EQ_U64(test, expected_answered, 3);
    CHECK_EQ_U64(test, track.answer_count, 3);
    CHECK_EQ_I64(test, replay_open(&report), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].answered, expected_answered);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, expected_last.len);
    CHECK(test, memcmp(fx_books[FIRST].last.bytes, expected_last.bytes, expected_last.len) == 0);
    check_replay_answers(test);
    evhost_close(&replay_host);
}

CTEST_SUITE("https_gap",
            {"three_calls_let_a_request_leave_before_the_second", t_three_calls_let_a_request_leave_before_the_second},
            {"a_chain_of_calls_lets_a_request_leave_before_the_second", t_a_chain_of_calls_lets_a_request_leave_before_the_second},
            {"a_three_turn_page_leaves_before_the_second_call", t_a_three_turn_page_leaves_before_the_second_call},
            {"gap_turns_do_not_sleep_and_are_not_calm_or_resting", t_gap_turns_do_not_sleep_and_are_not_calm_or_resting},
            {"a_flood_still_starts_queued_calls_before_start_by", t_a_flood_still_starts_queued_calls_before_start_by},
            {"one_call_at_a_time_in_queue_order", t_one_call_at_a_time_in_queue_order},
            {"held_answer_stays_busy_and_holds_gap", t_held_answer_stays_busy_and_holds_gap},
            {"indoors_still_holds_every_call_back", t_indoors_still_holds_every_call_back},
            {"empty_queue_changes_nothing", t_empty_queue_changes_nothing},
            {"a_refused_call_without_exchange_needs_no_gap", t_a_refused_call_without_exchange_needs_no_gap},
            {"replay_gives_the_same_end", t_replay_gives_the_same_end})
