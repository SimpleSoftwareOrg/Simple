#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/input/input.h"
#include "systems/desk/guest/screen/screen.h"

enum {
    INTEG_AREA_BYTES = 131072,
    INTEG_STEP_BYTES = 16384,
    INTEG_JOURNAL_BYTES = 262144,
    INTEG_SYSTEM = 1
};

static _Alignas(8) unsigned char integ_area[INTEG_AREA_BYTES];
static _Alignas(8) unsigned char integ_journal[INTEG_JOURNAL_BYTES];
static console_lock_state integ_lock_state;
static screen_state integ_screen_state;
static input_state integ_input_state;
static evtest_kit integ_lock_kit;
static evtest_kit integ_screen_kit;
static const int64_t integ_time_us = INT64_C(1700000000000000);

static const ev_instance integ_lock_instances[] = {
    {.module = &console_lock_module, .state = &integ_lock_state, .state_bytes = sizeof integ_lock_state},
};

static const ev_instance integ_screen_instances[] = {
    {.module = &screen_module, .state = &integ_screen_state, .state_bytes = sizeof integ_screen_state},
};

static const ev_subsystem integ_lock_sub = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = integ_lock_instances,
    .instance_count = 1,
};

static const ev_subsystem integ_screen_sub = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = integ_screen_instances,
    .instance_count = 1,
};

static const ev_kind_ref integ_lock_inputs[] = {
    {GUEST_CONSOLE_PROBED, &guest_console_probed_entry},
    {GUEST_CONSOLE_TICK, &guest_console_tick_entry},
    {GUEST_CLOCK_TICK, &clock_tick_entry},
    {GUEST_CONSOLE_SETTINGS_SET, &guest_console_settings_set_entry},
    {GUEST_CONSOLE_LANDMARK_SET, &guest_console_landmark_set_entry},
    {GUEST_CONSOLE_LANDMARK_CHECKED, &guest_console_landmark_checked_entry},
};

static const ev_kind_ref integ_screen_inputs[] = {
    {GUEST_SCREEN_WANTED, &guest_screen_wanted_entry},
    {GUEST_SCREEN_SIZE_SET, &guest_screen_size_set_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
};

static bool integ_open_benches(void) {
    evtest_config lock_cfg = {
        .system_name = "desk", .subsystem = &integ_lock_sub, .module = "guest.console_lock",
        .area = integ_area, .area_bytes = 65536, .system_number = INTEG_SYSTEM,
    };
    evtest_kit_config lock_extra = {
        .journal = integ_journal, .journal_bytes = 131072, .step_bytes = INTEG_STEP_BYTES,
        .inputs = integ_lock_inputs, .input_count = 6,
    };
    evtest_config screen_cfg = {
        .system_name = "desk", .subsystem = &integ_screen_sub, .module = "guest.screen",
        .area = integ_area + 65536, .area_bytes = 65536, .system_number = INTEG_SYSTEM,
    };
    evtest_kit_config screen_extra = {
        .journal = integ_journal + 131072, .journal_bytes = 131072, .step_bytes = INTEG_STEP_BYTES,
        .inputs = integ_screen_inputs, .input_count = 4,
    };
    memset(&integ_lock_state, 0, sizeof integ_lock_state);
    memset(&integ_screen_state, 0, sizeof integ_screen_state);
    memset(&integ_input_state, 0, sizeof integ_input_state);
    if (evtest_kit_open(&integ_lock_kit, &lock_cfg, &lock_extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_open(&integ_screen_kit, &screen_cfg, &screen_extra, NULL) == EVTEST_OK;
}

static bool integ_forward_lock_output(evtest_kit *src_kit, evtest_kit *dst_kit, uint16_t expected_kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest_event event;
    if (evtest_output_count(&src_kit->bench) != 1u) return false;
    if (!evtest_output(&src_kit->bench, 0u, &head, &payload)) return false;
    if (head.kind != expected_kind) return false;
    event.kind = head.kind;
    event.len = head.len;
    event.payload = payload;
    event.time_us = integ_time_us;
    event.stored = true;
    return evtest_kit_step(dst_kit, &event) == EVTEST_OK;
}

static bool module_handles_kind(const ev_module *module, uint16_t kind) {
    for (uint32_t index = 0; index < module->handler_count; index++) {
        if (module->handlers[index].kind == kind) return true;
    }
    return false;
}

static bool module_folds_kind(const ev_module *module, uint16_t kind) {
    for (uint32_t sel_idx = 0; sel_idx < module->selector_count; sel_idx++) {
        const ev_selector *selector = &module->selectors[sel_idx];
        for (uint32_t fold_idx = 0; fold_idx < selector->fold_count; fold_idx++) {
            if (selector->folds[fold_idx].kind == kind) return true;
        }
    }
    return false;
}

static bool integ_step_event(evtest_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = integ_time_us, .stored = true};
    return evtest_kit_step(kit, &event) == EVTEST_OK;
}

__attribute__((noinline)) static void integ_lock_console_and_setup_screen(ctest_t *test) {
    guest_screen_size_set size_ev = {.width = 1280u, .height = 800u, .reserved = {0}};
    guest_console_settings_set settings = {.probe_limit_ticks = 10u, .rest_ticks = 0u, .reserved = {0}};
    guest_console_landmark_set site = {.playbook_hash = {1}, .landmark_code = 7u, .site_id = 1u, .reserved = {0}};
    guest_console_probed held = {.probe_time_us = 10, .status = GUEST_CONSOLE_PROBE_HELD, .reserved = {0}};
    CHECK(test, integ_open_benches());
    CHECK(test, integ_step_event(&integ_screen_kit, GUEST_SCREEN_SIZE_SET, &size_ev, sizeof size_ev));
    CHECK(test, integ_step_event(&integ_lock_kit, GUEST_CONSOLE_SETTINGS_SET, &settings, sizeof settings));
    CHECK(test, integ_step_event(&integ_lock_kit, GUEST_CONSOLE_LANDMARK_SET, &site, sizeof site));
    CHECK(test, integ_step_event(&integ_lock_kit, GUEST_CONSOLE_PROBED, &held, sizeof held));
    CHECK(test, integ_forward_lock_output(&integ_lock_kit, &integ_screen_kit, GUEST_CONSOLE_LOCKED));
}

__attribute__((noinline)) static void check_locked_screen_refuses(ctest_t *test) {
    guest_screen_wanted want_ev = {.step_num = 1u, .short_lived = 0u, .reserved = {0}};
    guest_screen_refused refused;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, integ_step_event(&integ_screen_kit, GUEST_SCREEN_WANTED, &want_ev, sizeof want_ev));
    CHECK(test, evtest_output(&integ_screen_kit.bench, 0u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, GUEST_SCREEN_REFUSED);
    memcpy(&refused, payload, sizeof refused);
    CHECK_EQ_U64(test, refused.reason, 1);
}

static void t_console_lock_gates_screen_captures(ctest_t *test) {
    guest_console_probed free_ev = {.probe_time_us = 20, .status = GUEST_CONSOLE_PROBE_FREE, .reserved = {0}};
    guest_console_landmark_wanted wanted;
    guest_console_landmark_checked checked;
    ev_head head;
    const unsigned char *payload = NULL;
    integ_lock_console_and_setup_screen(test);
    CHECK(test, screen_is_console_locked(&integ_screen_state));
    check_locked_screen_refuses(test);
    CHECK(test, integ_step_event(&integ_lock_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev));
    CHECK(test, evtest_output(&integ_lock_kit.bench, 0u, &head, &payload));
    memcpy(&wanted, payload, sizeof wanted);
    checked = (guest_console_landmark_checked){wanted.check_id, wanted.site_id, 1u, {0}};
    CHECK(test, integ_step_event(&integ_lock_kit, GUEST_CONSOLE_LANDMARK_CHECKED, &checked, sizeof checked));
    CHECK(test, integ_forward_lock_output(&integ_lock_kit, &integ_screen_kit, GUEST_CONSOLE_UNLOCKED));
    CHECK(test, !screen_is_console_locked(&integ_screen_state));
}

static void t_input_module_lock_subscription_audit(ctest_t *test) {
    CHECK(test, module_folds_kind(&screen_module, GUEST_CONSOLE_LOCKED));
    CHECK(test, module_folds_kind(&screen_module, GUEST_CONSOLE_UNLOCKED));
    CHECK(test, !module_handles_kind(&input_module, GUEST_CONSOLE_LOCKED));
    CHECK(test, !module_handles_kind(&input_module, GUEST_CONSOLE_UNLOCKED));
    CHECK(test, module_folds_kind(&input_module, GUEST_CONSOLE_LOCKED));
    CHECK(test, module_folds_kind(&input_module, GUEST_CONSOLE_UNLOCKED));
}

CTEST_SUITE("console_lock_integration",
            {"console_lock_gates_screen_captures", t_console_lock_gates_screen_captures},
            {"input_module_lock_subscription_audit", t_input_module_lock_subscription_audit})
