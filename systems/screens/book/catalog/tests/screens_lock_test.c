#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/screens/book/catalog/screens_catalog.h"
#include "systems/screens/book/catalog/screens_lock.h"

static void t_the_kinds_stand_in_their_order(ctest_t *test) {
    CHECK_EQ_U64(test, screens_catalog.entry_count, SCREENS_ENTRIES);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_TRIED) == &screenbook_tried_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_KEPT) == &screenbook_kept_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_DROPPED) == &screenbook_dropped_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&screens_catalog, SCREENS_DECLARE_ROW) == &declare_row_entry);
}

static void t_the_layout_holds_and_the_lock_matches(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&screens_catalog, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&screens_catalog, screens_lock, screens_lock_len, &lock), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

static void t_the_tools_can_be_declared(ctest_t *test) {
    const declare_table table = {.tools = screens_rows, .tool_count = SCREENS_TOOLS};
    CHECK_EQ_I64(test, declare_table_check(&table), DECLARE_FINE);
}

CTEST_SUITE("screens_lock",
            {"the_kinds_stand_in_their_order", t_the_kinds_stand_in_their_order},
            {"the_layout_holds_and_the_lock_matches", t_the_layout_holds_and_the_lock_matches},
            {"the_tools_can_be_declared", t_the_tools_can_be_declared})
