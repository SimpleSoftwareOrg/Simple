#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

enum { ENDS_ACTS = 5, ENDS_CAUSES = 5, ENDS_PAYLOAD = 16, ENDS_START = 2 };

typedef struct ends_cause {
    uint16_t kind;
    uint32_t len;
} ends_cause;

static const ends_cause ends_causes[ENDS_CAUSES] = {
    {GUEST_INPUT_END_WANTED, sizeof(guest_input_end_wanted)},
    {GUEST_CONSOLE_LOCKED, sizeof(guest_console_locked)},
    {GUEST_CONSOLE_UNLOCKED, sizeof(guest_console_unlocked)},
    {GUEST_MONITOR_DOWN, sizeof(guest_monitor_down)},
    {EV_KIND_STARTED, sizeof(ev_started)},
};

static const unsigned char ends_payload[ENDS_PAYLOAD];

static evtest_rc ends_step(const ends_cause *cause) {
    if (cause->kind == EV_KIND_STARTED) return evtest_kit_start(input_bench_kit(), ENDS_START, bench_base_time_us);
    return bench_step_raw(cause->kind, ends_payload, cause->len);
}

static evtest_rc ends_begin(uint32_t act) {
    guest_input_blob_type_wanted blob = {.blob_hash = {1u}, .length = 3u, .key_events = 4u};
    if (act == 0u) return bench_move(200u, 200u, 1u);
    if (act == 1u) return bench_click(900u, 600u, GUEST_BTN_LEFT, 0u);
    if (act == 2u) return bench_type((const unsigned char *)"ab", 2u);
    if (act == 3u) return bench_key(GUEST_KEY_TAB, GUEST_MOD_SHIFT, 0u, 1u);
    return input_audit_blob_type(&blob);
}

static bool ends_open(void) {
    return input_bench_open() && bench_set_frame(1280u, 800u) == EVTEST_OK && bench_start_run(1u, 1u) == EVTEST_OK;
}

static void ends_check_one(ctest_t *test, uint32_t act, const ends_cause *cause) {
    CHECK(test, ends_open());
    CHECK_EQ_I64(test, ends_begin(act), EVTEST_OK);
    CHECK(test, bench_state()->active_kind != INPUT_ACTIVE_IDLE);
    uint64_t old_part = bench_last_req_id();
    CHECK_EQ_I64(test, ends_step(cause), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0u);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_I64(test, input_bench_sent(old_part), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0u);
    CHECK_EQ_I64(test, bench_click(400u, 300u, GUEST_BTN_LEFT, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0u), GUEST_INPUT_POINTER_MOVE);
}

static void t_every_cause_ends_every_act_without_a_word(ctest_t *test) {
    for (uint32_t act = 0u; act < ENDS_ACTS; act++) {
        for (uint32_t cause = 0u; cause < ENDS_CAUSES; cause++) ends_check_one(test, act, &ends_causes[cause]);
    }
}

static void t_a_new_start_remembers_the_chord_until_a_part_is_confirmed(ctest_t *test) {
    CHECK(test, ends_open());
    CHECK_EQ_I64(test, ends_begin(3u), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->cut_at_start, 0u);
    for (uint32_t start = 2u; start < 4u; start++) {
        CHECK_EQ_I64(test, evtest_kit_start(input_bench_kit(), start, 1), EVTEST_OK);
        CHECK_EQ_U64(test, bench_state()->cut_at_start, INPUT_ACTIVE_KEY);
    }
    CHECK_EQ_I64(test, bench_click(400u, 300u, GUEST_BTN_LEFT, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, input_bench_sent(bench_last_req_id()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_state()->cut_at_start, 0u);
}

static void t_a_late_answer_does_not_move_the_next_act_on(ctest_t *test) {
    CHECK(test, ends_open());
    CHECK_EQ_I64(test, bench_click(900u, 600u, GUEST_BTN_LEFT, 0u), EVTEST_OK);
    uint64_t old_part = bench_last_req_id();
    CHECK_EQ_I64(test, ends_step(&ends_causes[0]), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(400u, 300u, GUEST_BTN_LEFT, 0u), EVTEST_OK);
    uint64_t new_part = bench_last_req_id();
    CHECK(test, new_part != old_part);
    CHECK_EQ_I64(test, input_bench_sent(old_part), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0u);
    CHECK_EQ_I64(test, bench_failed(old_part, 5u), EVTEST_OK);
    CHECK_EQ_U64(test, input_bench_outputs(), 0u);
    CHECK_EQ_I64(test, input_bench_sent(new_part), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0u), GUEST_INPUT_BUTTON);
}

static void t_an_end_with_nothing_under_way_changes_nothing(ctest_t *test) {
    static input_state before;
    CHECK(test, ends_open());
    memcpy(&before, bench_state(), sizeof before);
    for (uint32_t cause = 0u; cause < ENDS_CAUSES; cause++) CHECK_EQ_I64(test, ends_step(&ends_causes[cause]), EVTEST_OK);
    CHECK(test, input_audit_state_equals(&before));
}

CTEST_SUITE("input_ends",
            {"a_new_start_remembers_the_chord_until_a_part_is_confirmed",
             t_a_new_start_remembers_the_chord_until_a_part_is_confirmed},
            {"every_cause_ends_every_act_without_a_word", t_every_cause_ends_every_act_without_a_word},
            {"a_late_answer_does_not_move_the_next_act_on", t_a_late_answer_does_not_move_the_next_act_on},
            {"an_end_with_nothing_under_way_changes_nothing", t_an_end_with_nothing_under_way_changes_nothing})
