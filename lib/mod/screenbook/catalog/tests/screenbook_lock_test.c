#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_catalog.h"
#include "lib/mod/screenbook/catalog/screenbook_lock.h"
#include "lib/rt/evcat/evcat.h"

static void t_the_layout_holds_and_the_lock_matches(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&screenbook_library, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&screenbook_library, screenbook_lock, screenbook_lock_len, &lock), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

static void t_the_three_kinds_stand_in_their_order(ctest_t *test) {
    CHECK_EQ_U64(test, screenbook_library.entry_count, 3);
    CHECK(test, screenbook_library.entries[0] == &screenbook_tried_entry);
    CHECK(test, screenbook_library.entries[1] == &screenbook_kept_entry);
    CHECK(test, screenbook_library.entries[2] == &screenbook_dropped_entry);
}

CTEST_SUITE("screenbook_lock",
            {"the_layout_holds_and_the_lock_matches", t_the_layout_holds_and_the_lock_matches},
            {"the_three_kinds_stand_in_their_order", t_the_three_kinds_stand_in_their_order})
