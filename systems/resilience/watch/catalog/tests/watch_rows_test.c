#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/resilience/watch/catalog/watch_catalog.h"

static const struct {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} kinds[] = {
    {RESILIENCE_WATCH_MACHINE_SEEN, 4096, &resilience_machine_seen_entry},
    {RESILIENCE_WATCH_LIST_SEEN, 4097, &resilience_list_seen_entry},
    {RESILIENCE_WATCH_COPY_SEEN, 4098, &resilience_copy_seen_entry},
    {RESILIENCE_WATCH_TAIL_ASIDE, 4099, &resilience_tail_aside_entry},
    {RESILIENCE_WATCH_ACT_UNKNOWN, 4100, &resilience_act_unknown_entry},
    {RESILIENCE_WATCH_EVENT_ASIDE, 4101, &resilience_event_aside_entry},
    {RESILIENCE_WATCH_FILE_MISSING, 4102, &resilience_file_missing_entry},
    {RESILIENCE_WATCH_FILES_SEEN, 4103, &resilience_files_seen_entry},
    {RESILIENCE_WATCH_WAY_SEEN, 4104, &resilience_way_seen_entry},
    {RESILIENCE_WATCH_OUTSIDE_SEEN, 4105, &resilience_outside_seen_entry},
    {RESILIENCE_WATCH_RESTART_ASKED, 4106, &resilience_restart_asked_entry},
    {RESILIENCE_WATCH_MACHINE_BUSY, 4107, &resilience_machine_busy_entry},
    {RESILIENCE_WATCH_HOLD_RESTART, 4108, &resilience_hold_restart_entry},
    {RESILIENCE_WATCH_EMPTY_MACHINE, 4109, &resilience_empty_machine_entry},
    {RESILIENCE_WATCH_RESTART_NOW, 4110, &resilience_restart_now_entry},
    {RESILIENCE_WATCH_RESTART_DONE, 4111, &resilience_restart_done_entry},
    {RESILIENCE_WATCH_HAND_OVER, 4112, &resilience_hand_over_entry},
    {RESILIENCE_WATCH_WARNED, 4113, &resilience_warned_entry},
    {RESILIENCE_WATCH_OVER, 4114, &resilience_over_entry},
    {RESILIENCE_WATCH_CLOCK_TICK, 4115, &clock_tick_entry},
    {RESILIENCE_WATCH_CLOCK_WAKE, 4116, &clock_wake_entry},
};

static void t_every_kind_has_its_fixed_number(ctest_t *test) {
    CHECK_EQ_U64(test, resilience_watch_catalog.entry_count, 21);
    CHECK_EQ_U64(test, sizeof kinds / sizeof kinds[0], 21);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK_EQ_U64(test, kinds[index].kind, kinds[index].number);
        CHECK(test, evcat_entry(&resilience_watch_catalog, kinds[index].kind) == kinds[index].entry);
    }
}

static void t_the_whole_library_stands_first_in_its_own_order(ctest_t *test) {
    CHECK_EQ_U64(test, resilience_library.entry_count, 19);
    for (uint16_t index = 0; index < resilience_library.entry_count; index++) {
        CHECK(test, resilience_watch_catalog.entries[index] == resilience_library.entries[index]);
    }
}

CTEST_SUITE("watch_rows",
            {"every_kind_has_its_fixed_number", t_every_kind_has_its_fixed_number},
            {"the_whole_library_stands_first_in_its_own_order", t_the_whole_library_stands_first_in_its_own_order})
