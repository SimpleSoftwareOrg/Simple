#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog_bridge/catalog_bridge.h"

static void t_catalog_bridge_pins_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_GUEST_CLICK_WANTED, 8223);
    CHECK_EQ_U64(test, WORK_GUEST_TYPE_WANTED, 8224);
    CHECK_EQ_U64(test, WORK_GUEST_KEY_WANTED, 8225);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_WANTED, 8226);
    CHECK_EQ_U64(test, WORK_GUEST_INPUT_REFUSED, 8227);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_FRAME, 8228);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_REFUSED, 8229);
    CHECK_EQ_U64(test, WORK_GUEST_CONSOLE_LOCKED, 8230);
    CHECK_EQ_U64(test, WORK_GUEST_MOVE_WANTED, 8251);
    CHECK_EQ_U64(test, WORK_GUEST_INPUT_DONE, 8252);
    CHECK_EQ_U64(test, WORK_GUEST_MONITOR_DOWN, 8253);
    CHECK_EQ_U64(test, WORK_GUEST_VM_EVENT, 8254);
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_WANTED, 8269);
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_CHECKED, 8270);
}

static void t_catalog_bridge_pins_layouts_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_guest_click_wanted), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_move_wanted), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_type_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_key_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_input_refused), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_frame), 64);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_refused), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_console_locked), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_input_done), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_monitor_down), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_vm_event), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_landmark_wanted), 48);
    CHECK_EQ_U64(test, sizeof(work_guest_landmark_checked), 16);
    CHECK_EQ_U64(test, offsetof(work_guest_landmark_wanted, reserved), 46);
    CHECK_EQ_U64(test, offsetof(work_guest_landmark_checked, reserved), 11);
    CHECK_EQ_U64(test, WORK_BRIDGE_TEXT_MAX, 2048);
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_WANTED_BYTES, 48);
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_CHECKED_BYTES, 16);
}

static void t_catalog_bridge_pins_seam_kinds_and_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_SITE_START_ALLOWED, 8231);
    CHECK_EQ_U64(test, WORK_TYPED_FIELDS, 8232);
    CHECK_EQ_U64(test, WORK_RUN_STOP_DETAIL, 8233);
    CHECK_EQ_U64(test, WORK_VERIFY_REPLIED, 8234);
    CHECK_EQ_U64(test, WORK_VERIFY_TIMEOUT_SET, 8255);
    CHECK_EQ_U64(test, WORK_QKIND_LANDMARK, 4);
    CHECK_EQ_U64(test, WORK_QKIND_MAX, 4);
    CHECK_EQ_U64(test, sizeof(work_site_start_allowed), 104);
    CHECK_EQ_U64(test, sizeof(work_typed_field), 40);
    CHECK_EQ_U64(test, sizeof(work_typed_fields), 48);
    CHECK_EQ_U64(test, sizeof(work_run_stop_detail), 16);
    CHECK_EQ_U64(test, sizeof(work_verify_replied), 48);
    CHECK_EQ_U64(test, sizeof(work_verify_timeout_set), 8);
    CHECK_EQ_U64(test, offsetof(work_verify_replied, question_kind), 44);
    CHECK_EQ_U64(test, offsetof(work_run_stop_detail, detail), 6);
}

CTEST_SUITE("catalog_bridge",
            {"catalog_bridge_pins_kinds_and_sizes", t_catalog_bridge_pins_kinds_and_sizes},
            {"catalog_bridge_pins_layouts_and_limits", t_catalog_bridge_pins_layouts_and_limits},
            {"catalog_bridge_pins_seam_kinds_and_layouts", t_catalog_bridge_pins_seam_kinds_and_layouts})
