#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/input/tests/input_bench.h"
#include "systems/desk/shared/key_plan/key_plan.h"

enum { TYPING_AREA = 16384, TYPING_JOURNAL = 65536, TYPING_STEP = 4096 };

static _Alignas(8) unsigned char typing_area[TYPING_AREA];
static _Alignas(8) unsigned char typing_journal[TYPING_JOURNAL];
static guest_gate_state typing_gate_state;
static const guest_gate_state typing_gate_initial = {.locked = 1u, .reserved = {0}};
static evtest_kit typing_gate;
static bench_trace typing_keys;

static const ev_instance typing_instances[] = {
    {.module = &guest_gate_module, .state = &typing_gate_state, .initial = &typing_gate_initial,
     .state_bytes = sizeof typing_gate_state},
};

static const ev_subsystem typing_subsystem = {
    .name = "guest", .catalog = &guest_catalog, .instances = typing_instances, .instance_count = 1};

static const ev_kind_ref typing_inputs[] = {
    {GUEST_INPUT_KEY, &guest_input_key_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
};

static evtest_rc typing_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_base_time_us,
                          .stored = true};
    return evtest_kit_step(&typing_gate, &event);
}

static bool typing_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &typing_subsystem, .module = "guest.guest_gate",
                            .area = typing_area, .area_bytes = sizeof typing_area, .system_number = 1};
    evtest_kit_config extra = {.journal = typing_journal, .journal_bytes = sizeof typing_journal,
                               .step_bytes = TYPING_STEP, .inputs = typing_inputs,
                               .input_count = sizeof typing_inputs / sizeof typing_inputs[0]};
    guest_console_unlocked unlocked = {{0}};
    if (evtest_kit_open(&typing_gate, &config, &extra, NULL) != EVTEST_OK) return false;
    return typing_step(GUEST_CONSOLE_UNLOCKED, &unlocked, sizeof unlocked) == EVTEST_OK;
}

static bool typing_passes(const bench_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (typing_step(GUEST_INPUT_KEY, record->bytes, record->len) != EVTEST_OK) return false;
    if (!evtest_output(&typing_gate.bench, 0, &head, &payload)) return false;
    return head.kind == GUEST_DRIVER_KEY && memcmp(payload, record->bytes, record->len) == 0;
}

static void t_a_mixed_text_passes_the_gate_key_for_key(ctest_t *test) {
    const char *text = "Ab1! Ж„я–€№ Ab1! Ж„я–€№ Ab1! Ж„я–€№";
    uint64_t steps = 0;
    uint32_t passed = 0;
    CHECK(test, key_plan_text_count((const uint8_t *)text, strlen(text), &steps));
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_type((const unsigned char *)text, (uint16_t)strlen(text)), EVTEST_OK);
    memset(&typing_keys, 0, sizeof typing_keys);
    CHECK(test, bench_drain_sent(&typing_keys));
    CHECK(test, typing_open());
    for (uint32_t index = 0; index < typing_keys.count; index++) {
        if (typing_keys.items[index].kind != GUEST_INPUT_KEY) continue;
        CHECK(test, typing_passes(&typing_keys.items[index]));
        passed++;
    }
    CHECK(test, steps > 50);
    CHECK_EQ_U64(test, passed, steps);
}

static void typing_test_file_keys(ctest_t *test) {
    uint32_t allowed = 0u;
    for (uint16_t key = 0u; key <= GUEST_KEY_MAX; key++) {
        allowed += guest_gate_file_key_allowed(key) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, allowed, 50u);
    CHECK(test, !guest_gate_file_key_allowed(GUEST_KEY_ENTER));
    CHECK(test, !guest_gate_file_key_allowed(GUEST_KEY_TAB));
    CHECK(test, !guest_gate_file_key_allowed(GUEST_KEY_ESCAPE));
    CHECK(test, !guest_gate_file_key_allowed(GUEST_KEY_CTRL));
}

static void typing_test_file_keys_cover_the_plan(ctest_t *test) {
    uint32_t outside = 0u;
    for (uint32_t code_point = 0x20u; code_point <= 0x10FFFFu; code_point++) {
        key_plan_step steps[KEY_PLAN_STEPS_MAX];
        uint32_t count = key_plan_goes_in(code_point) ? key_plan_code_point(code_point, steps) : 0u;
        for (uint32_t step = 0u; step < count; step++) {
            outside += guest_gate_file_key_allowed(steps[step].key_code) ? 0u : 1u;
        }
    }
    CHECK_EQ_U64(test, outside, 0u);
}

CTEST_SUITE("guest_gate_typing",
            {"a_mixed_text_passes_the_gate_key_for_key", t_a_mixed_text_passes_the_gate_key_for_key},
            {"file_keys", typing_test_file_keys},
            {"file_keys_cover_the_plan", typing_test_file_keys_cover_the_plan})
