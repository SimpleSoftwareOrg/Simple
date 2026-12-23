#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void t_guestmon_sizes_and_codes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(guestmon_pointer_move), 16u);
    CHECK_EQ_U64(test, sizeof(guestmon_button), 16u);
    CHECK_EQ_U64(test, sizeof(guestmon_key), 16u);
    CHECK_EQ_U64(test, sizeof(guestmon_screendump), 8u);
    CHECK_EQ_U64(test, sizeof(guestmon_done), 16u);
    CHECK_EQ_U64(test, sizeof(guestmon_shot_done), 56u);
    CHECK_EQ_U64(test, sizeof(guestmon_failed), 24u);
    CHECK_EQ_U64(test, sizeof(guestmon_up), 8u);
    CHECK_EQ_U64(test, sizeof(guestmon_down), 16u);
    CHECK_EQ_U64(test, sizeof(guestmon_vm_event), 16u);
    CHECK_EQ_U64(test, GUESTMON_AXIS_MAX, 32767u);
    CHECK_EQ_U64(test, GUESTMON_KEY_CODE_MAX, 65u);
    CHECK_EQ_U64(test, GUESTMON_SHOT_MAX_BYTES, 1048576u);
    CHECK_EQ_U64(test, GUESTMON_BTN_LEFT, 1u);
    CHECK_EQ_U64(test, GUESTMON_BTN_MIDDLE, 2u);
    CHECK_EQ_U64(test, GUESTMON_BTN_RIGHT, 3u);
    CHECK_EQ_U64(test, GUESTMON_FAIL_DOWN, 1u);
    CHECK_EQ_U64(test, GUESTMON_FAIL_BLOB, 10u);
    CHECK_EQ_U64(test, GUESTMON_DOWN_CONNECT, 1u);
    CHECK_EQ_U64(test, GUESTMON_DOWN_TIMEOUT, 8u);
    CHECK_EQ_U64(test, GUESTMON_VM_STOP, 1u);
    CHECK_EQ_U64(test, GUESTMON_VM_SHUTDOWN, 2u);
    CHECK_EQ_U64(test, GUESTMON_VM_RESET, 3u);
}

static void t_guestmon_every_entry_is_external_consumed_no_tail(ctest_t *test) {
    evcat_report report;
    for (uint16_t idx = 0u; idx < guestmon_library.entry_count; idx++) {
        const ev_entry *entry = guestmon_library.entries[idx];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    }
}

CTEST_SUITE("guestmon_rows",
            {"guestmon_sizes_and_codes_pinned", t_guestmon_sizes_and_codes_pinned},
            {"guestmon_every_entry_is_external_consumed_no_tail", t_guestmon_every_entry_is_external_consumed_no_tail})
