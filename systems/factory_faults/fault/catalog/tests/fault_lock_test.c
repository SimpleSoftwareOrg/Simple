#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_faults/fault/catalog/fault_catalog.h"
#include "systems/factory_faults/fault/catalog/fault_lock.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

typedef struct fault_place {
    uint16_t kind;
    const ev_entry *entry;
} fault_place;

static const fault_place places[] = {
    {FAULT_EVENT_OPENED, &fault_opened_entry},
    {FAULT_EVENT_REFUSED, &fault_refused_entry},
    {FAULT_EVENT_KINDED, &fault_kinded_entry},
    {FAULT_EVENT_ANSWERED, &fault_answered_entry},
    {FAULT_EVENT_PROVEN, &fault_proven_entry},
    {FAULT_EVENT_EXCUSE_WANTED, &fault_excuse_wanted_entry},
    {FAULT_EVENT_EXCUSED, &fault_excused_entry},
    {FAULT_EVENT_CONTROL_WANTED, &fault_control_wanted_entry},
    {FAULT_EVENT_SWEEP_WANTED, &fault_sweep_wanted_entry},
    {FAULT_EVENT_WORK_CLOSED, &fault_work_closed_entry},
    {FAULT_EVENT_WISH_LOST, &fault_wish_lost_entry},
    {FAULT_EVENT_EXCUSE_LOST, &fault_excuse_lost_entry},
    {FAULT_EVENT_WORK_UNDONE, &fault_work_undone_entry},
    {FAULT_EVENT_CLOSED, &fault_closed_entry},
    {FAULT_EVENT_OPENED_AGAIN, &fault_opened_again_entry},
    {FAULT_EVENT_GUARD_FAILED, &fault_guard_failed_entry},
    {FAULT_EVENT_CALL_ASKED, &call_asked_entry},
    {FAULT_EVENT_CALL_REPLY, &call_reply_entry},
    {FAULT_EVENT_DECLARE_ROW, &declare_row_entry},
    {FAULT_EVENT_CALLER_ASK, &caller_ask_entry},
    {FAULT_EVENT_CALLER_KNOWN, &caller_known_entry},
    {FAULT_EVENT_CALLER_REFUSED, &caller_refused_entry},
    {FAULT_EVENT_CLOCK_TICK, &clock_tick_entry},
    {FAULT_EVENT_CLOCK_WAKE, &clock_wake_entry},
    {FAULT_EVENT_IO_BLOB_PART, &io_blob_part_entry},
    {FAULT_EVENT_IO_BLOB_CLOSE, &io_blob_close_entry},
    {FAULT_EVENT_IO_BLOB_STORED, &io_blob_stored_entry},
};

static size_t count_lines(const char *text) {
    size_t found = 0;
    size_t length = strlen(text);
    for (size_t position = 0; position + length <= fault_lock_len; position++) {
        bool starts_line = position == 0 || fault_lock[position - 1] == '\n';
        if (starts_line && memcmp(fault_lock + position, text, length) == 0) found++;
    }
    return found;
}

static void t_fault_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&fault_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_fault_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&fault_catalog, fault_lock, fault_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_has_16_entries_of_its_own_and_11_of_libraries(ctest_t *test) {
    CHECK_EQ_STR(test, fault_catalog.name, "faults.fault");
    CHECK_EQ_U64(test, fault_catalog.scope, 1);
    CHECK_EQ_U64(test, fault_catalog.entry_count, FAULT_KIT_ENTRIES + 11);
    CHECK_EQ_U64(test, count_lines("lock 1 faults.fault 1\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 fault.opened "), 1);
    CHECK_EQ_U64(test, count_lines("15 fault.guard_failed "), 1);
    CHECK_EQ_U64(test, count_lines("26 io.blob_stored "), 1);
    CHECK_EQ_U64(test, count_lines("head 27 "), 1);
}

static void t_a_kind_is_the_place_in_the_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof places / sizeof places[0], fault_catalog.entry_count);
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        CHECK_EQ_U64(test, places[index].kind, EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&fault_catalog, places[index].kind) == places[index].entry);
    }
}

CTEST_SUITE("fault_lock",
            {"fault_catalog_layout_holds", t_fault_catalog_layout_holds},
            {"fault_lock_matches_catalog", t_fault_lock_matches_catalog},
            {"the_lock_has_16_entries_of_its_own_and_11_of_libraries", t_the_lock_has_16_entries_of_its_own_and_11_of_libraries},
            {"a_kind_is_the_place_in_the_catalog", t_a_kind_is_the_place_in_the_catalog})
