#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/system/desk_system.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

static desk_sys_kit driver_entries_kit;

static const ev_entry *desk_driver_entries_input(const ev_kind_ref *refs, uint16_t count, uint16_t kind) {
    for (uint16_t index = 0u; index < count; index++) {
        if (refs[index].kind == kind) return refs[index].entry;
    }
    return NULL;
}

static void desk_driver_entries_check_pair(ctest_t *test, uint16_t kind, const ev_entry *entry) {
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count, kind) == entry);
    CHECK(test, desk_driver_entries_input(desk_system.outlets, desk_system.outlet_count, kind) == entry);
}

static void desk_driver_entries_check_outlet(ctest_t *test, uint16_t kind, const ev_entry *entry) {
    CHECK(test, desk_driver_entries_input(desk_system.outlets, desk_system.outlet_count, kind) == entry);
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count, kind) == NULL);
}

static void t_desk_driver_entries_are_bound_in_system(ctest_t *test) {
    CHECK_EQ_U64(test, desk_system.input_count, 77);
    CHECK_EQ_U64(test, desk_system.outlet_count, 70);
    CHECK_EQ_U64(test, guest_catalog.entry_count, 57);
    CHECK_EQ_U64(test, guest_catalog.library_count, 3);
    desk_driver_entries_check_outlet(test, GUEST_GUESTMON_POINTER_MOVE, &guestmon_pointer_move_entry);
    desk_driver_entries_check_outlet(test, GUEST_GUESTMON_BUTTON, &guestmon_button_entry);
    desk_driver_entries_check_outlet(test, GUEST_GUESTMON_KEY, &guestmon_key_entry);
    desk_driver_entries_check_outlet(test, GUEST_GUESTMON_SCREENDUMP, &guestmon_screendump_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_DONE, &guestmon_done_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_SHOT_DONE, &guestmon_shot_done_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_FAILED, &guestmon_failed_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_UP, &guestmon_up_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_DOWN, &guestmon_down_entry);
    desk_driver_entries_check_pair(test, GUEST_GUESTMON_VM_EVENT, &guestmon_vm_event_entry);
    desk_driver_entries_check_outlet(test, GUEST_CONSOLELOCK_PROBE, &consolelock_probe_entry);
    desk_driver_entries_check_pair(test, GUEST_CONSOLELOCK_LOCKED, &consolelock_locked_entry);
    desk_driver_entries_check_pair(test, GUEST_CONSOLELOCK_UNLOCKED, &consolelock_unlocked_entry);
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count,
                                         WORK_OUTCALL_ANSWERED_BLOBS) == &outcall_answered_blobs_entry);
    CHECK(test, desk_driver_entries_input(desk_system.outlets, desk_system.outlet_count,
                                         WORK_OUTCALL_REQUEST_BLOBS) == &outcall_request_blobs_entry);
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count,
                                         WORK_FRAMECHECK_DONE) == &framecheck_done_entry);
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count,
                                         WORK_SCREEN_CHECKS_LOADED) == &work_screen_checks_loaded_entry);
    CHECK(test, desk_driver_entries_input(desk_system.outlets, desk_system.outlet_count,
                                         WORK_FRAMECHECK_WANTED) == &framecheck_wanted_entry);
    CHECK(test, desk_sys_kit_open(&driver_entries_kit));
}

static void t_desk_driver_entries_control_checks_input_bound(ctest_t *test) {
    CHECK(test, desk_driver_entries_input(desk_system.inputs, desk_system.input_count,
                                         WORK_CONTROL_CHECKS_LOADED) == &work_control_checks_loaded_entry);
}

CTEST_SUITE("desk_driver_entries",
            {"desk_driver_entries_are_bound_in_system", t_desk_driver_entries_are_bound_in_system},
            {"desk_driver_entries_control_checks_input_bound",
             t_desk_driver_entries_control_checks_input_bound})
