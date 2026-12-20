#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/catalog/channels_lock.h"

static void t_channels_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&channels_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_channels_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&channels_catalog, channels_lock, channels_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_channels_lock_is_stale_when_entry_removed(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = channels_catalog;
    shorter.entry_count = CHANNELS_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, channels_lock, channels_lock_len, &report),
                 EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("channels_lock",
            {"channels_layout_holds", t_channels_layout_holds},
            {"channels_lock_matches", t_channels_lock_matches},
            {"channels_lock_is_stale_when_entry_removed", t_channels_lock_is_stale_when_entry_removed})
