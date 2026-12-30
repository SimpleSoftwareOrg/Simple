#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/screens/foreign/screens_foreign.h"
#include "systems/screens/foreign/screens_foreign_lock.h"

static const ev_entry *const screens_foreign_listed[SCREENS_FOREIGN_COUNT] = {
    &call_request_9_entry,
    &endpoints_verdict_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
};

static void t_screens_foreign_lists_owner_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, screens_foreign.name, "screens.foreign");
    CHECK_EQ_U64(test, screens_foreign.scope, 15);
    CHECK_EQ_U64(test, screens_foreign.entry_count, 7);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_CALL_REQUEST_9, 61440);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_ENDPOINTS_VERDICT, 61441);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_PEOPLE_ADDED, 61442);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_PEOPLE_NAMED, 61443);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_PEOPLE_EMAIL_SET, 61444);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_PEOPLE_REMOVED, 61445);
    CHECK_EQ_U64(test, SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED, 61446);
    for (uint16_t index = 0; index < SCREENS_FOREIGN_COUNT; index++) {
        CHECK(test, screens_foreign.entries[index] == screens_foreign_listed[index]);
        CHECK(test, evcat_entry(&screens_foreign, 61440 + index) == screens_foreign_listed[index]);
        CHECK_EQ_I64(test, screens_foreign_listed[index]->border, EV_EXTERNAL);
    }
    CHECK(test, evcat_entry(&screens_foreign, 61447) == NULL);
}

static void t_screens_foreign_layout_and_lock_match(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&screens_foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&screens_foreign, screens_foreign_lock, screens_foreign_lock_len, &lock),
                 EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

CTEST_SUITE("screens_foreign_lock",
            {"screens_foreign_lists_owner_entries_in_order", t_screens_foreign_lists_owner_entries_in_order},
            {"screens_foreign_layout_and_lock_match", t_screens_foreign_layout_and_lock_match})
