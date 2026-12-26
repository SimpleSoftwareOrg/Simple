#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/shared/key_plan/key_plan.h"

enum {
    GATE_FUZZ_AREA = 16384,
    GATE_FUZZ_JOURNAL = 65536,
    GATE_FUZZ_STEP = 4096,
    GATE_FUZZ_EVENTS = 24
};

static _Alignas(8) unsigned char gate_fuzz_area[GATE_FUZZ_AREA];
static _Alignas(8) unsigned char gate_fuzz_journal[GATE_FUZZ_JOURNAL];
static guest_gate_state gate_fuzz_state;
static const guest_gate_state gate_fuzz_initial = {.locked = 1u, .reserved = {0}};
static evtest_kit gate_fuzz_kit;

static const ev_instance gate_fuzz_instances[] = {
    {.module = &guest_gate_module, .state = &gate_fuzz_state, .initial = &gate_fuzz_initial,
     .state_bytes = sizeof gate_fuzz_state},
};

static const ev_subsystem gate_fuzz_subsystem = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = gate_fuzz_instances,
    .instance_count = 1,
};

static const ev_kind_ref gate_fuzz_inputs[] = {
    {GUEST_INPUT_POINTER_MOVE, &guest_input_pointer_move_entry},
    {GUEST_INPUT_BUTTON, &guest_input_button_entry},
    {GUEST_INPUT_KEY, &guest_input_key_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {GUEST_INPUT_FAILED, &guest_input_failed_entry},
    {GUEST_INPUT_RUN_STARTED, &guest_input_run_started_entry},
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void gate_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool gate_fuzz_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &gate_fuzz_subsystem,
                            .module = "guest.guest_gate", .area = gate_fuzz_area,
                            .area_bytes = sizeof gate_fuzz_area, .system_number = 1};
    evtest_kit_config extra = {.journal = gate_fuzz_journal, .journal_bytes = sizeof gate_fuzz_journal,
                               .step_bytes = GATE_FUZZ_STEP, .inputs = gate_fuzz_inputs,
                               .input_count = sizeof gate_fuzz_inputs / sizeof gate_fuzz_inputs[0]};
    return evtest_kit_open(&gate_fuzz_kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint16_t gate_fuzz_dispatch_input(uint8_t choice, uint8_t arg, evtest_event *event) {
    guest_input_pointer_move move = {.request_id = arg, .pos_x = arg, .pos_y = arg, .delay_us = 1000};
    guest_input_button button = {.request_id = arg, .delay_us = 1000, .button = 1u, .pressed = arg & 1u};
    guest_input_key key_ev = {.request_id = arg, .delay_us = 1000, .key_code = 1u + (arg % GUEST_KEY_MAX), .pressed = arg & 1u};
    if (choice == 0u) {
        event->kind = GUEST_INPUT_POINTER_MOVE;
        event->len = sizeof move;
        event->payload = &move;
    } else if (choice == 1u) {
        event->kind = GUEST_INPUT_BUTTON;
        event->len = sizeof button;
        event->payload = &button;
    } else {
        event->kind = GUEST_INPUT_KEY;
        event->len = sizeof key_ev;
        event->payload = &key_ev;
    }
    gate_fuzz_require(evtest_kit_step(&gate_fuzz_kit, event) == EVTEST_OK);
    return event->kind;
}

static uint16_t gate_fuzz_dispatch(uint8_t tag, uint8_t arg) {
    evtest_event event = {.time_us = INT64_C(1700000000000000), .stored = true};
    guest_console_locked locked = {{0}};
    guest_console_unlocked unlocked = {{0}};
    uint8_t choice = tag % 5u;
    if (choice < 3u) return gate_fuzz_dispatch_input(choice, arg, &event);
    event.kind = choice == 3u ? GUEST_CONSOLE_LOCKED : GUEST_CONSOLE_UNLOCKED;
    event.len = choice == 3u ? sizeof locked : sizeof unlocked;
    event.payload = choice == 3u ? (const void *)&locked : (const void *)&unlocked;
    gate_fuzz_require(evtest_kit_step(&gate_fuzz_kit, &event) == EVTEST_OK);
    return event.kind;
}

static bool gate_fuzz_check_alt(const guest_gate_state *before, uint16_t key_code) {
    bool held = (before->held_mods & GUEST_MOD_ALT) != 0u;
    if (!held && key_code != GUEST_KEY_ALT && key_code != GUEST_KEY_HOME) return false;
    gate_fuzz_require(before->alt_right == 0u);
    gate_fuzz_require(before->held_mods == (held ? GUEST_MOD_ALT : 0u));
    gate_fuzz_require(key_code == (held ? GUEST_KEY_HOME : GUEST_KEY_ALT));
    return true;
}

static void gate_fuzz_check_held(const guest_gate_state *before, uint16_t key_code) {
    if (gate_fuzz_check_alt(before, key_code)) return;
    bool modifier = key_code == GUEST_KEY_SHIFT || key_code == GUEST_KEY_CTRL || key_code == GUEST_KEY_ALT_RIGHT;
    if ((before->held_mods & GUEST_MOD_CTRL) != 0u) {
        gate_fuzz_require(key_code == GUEST_KEY_SHIFT || key_code == GUEST_KEY_U);
        gate_fuzz_require(before->alt_right == 0u);
    }
    if (before->alt_right != 0u) gate_fuzz_require(modifier ? key_code != GUEST_KEY_CTRL : key_plan_layout_key(key_code));
    gate_fuzz_require(modifier || key_code < GUEST_KEY_F1);
}

static void gate_fuzz_check_out(const guest_gate_state *before) {
    ev_head head;
    const unsigned char *payload = NULL;
    guest_input_key emitted;
    if (!evtest_output(&gate_fuzz_kit.bench, 0, &head, &payload)) return;
    if (before->locked != 0u) gate_fuzz_require(head.kind == GUEST_INPUT_FAILED);
    if (head.kind != GUEST_DRIVER_KEY) return;
    memcpy(&emitted, payload, sizeof emitted);
    if (emitted.pressed != 0u) gate_fuzz_check_held(before, emitted.key_code);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t count = (uint32_t)(size / 2u);
    if (count > GATE_FUZZ_EVENTS) count = GATE_FUZZ_EVENTS;
    gate_fuzz_require(gate_fuzz_open());
    for (uint32_t index = 0; index < count; index++) {
        guest_gate_state before = gate_fuzz_state;
        uint16_t kind = gate_fuzz_dispatch(data[index * 2u], data[index * 2u + 1u]);
        if (kind == GUEST_CONSOLE_LOCKED) gate_fuzz_require(guest_gate_is_locked(&gate_fuzz_state));
        if (kind == GUEST_CONSOLE_UNLOCKED) gate_fuzz_require(!guest_gate_is_locked(&gate_fuzz_state));
        gate_fuzz_check_out(&before);
    }
    return 0;
}
