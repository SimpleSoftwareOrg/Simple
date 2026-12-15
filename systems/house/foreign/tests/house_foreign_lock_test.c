#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/foreign/house_foreign_lock.h"

static const ev_entry *const listed[HOUSE_FOREIGN_COUNT] = {
    &call_request_6_entry,
    &endpoints_verdict_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_series_set_entry,
    &calendar_event_series_set_entry,
    &calendar_series_removed_entry,
    &staff_contracts_role_set_entry,
    &notify_raise_entry,
};

static void t_the_catalog_lists_the_owner_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, house_foreign.name, "house.foreign");
    CHECK_EQ_U64(test, house_foreign.scope, EV_SCOPE_FOREIGN);
    CHECK_EQ_U64(test, house_foreign.entry_count, 18);
    CHECK_EQ_U64(test, HOUSE_FOREIGN_CALL_REQUEST_6, 61440);
    CHECK_EQ_U64(test, HOUSE_FOREIGN_STAFF_CONTRACTS_ROLE_SET, 61456);
    for (uint16_t index = 0; index < HOUSE_FOREIGN_COUNT; index++) {
        CHECK(test, house_foreign.entries[index] == listed[index]);
        CHECK(test, evcat_entry(&house_foreign, HOUSE_FOREIGN_CALL_REQUEST_6 + index) == listed[index]);
        CHECK_EQ_I64(test, listed[index]->border, EV_EXTERNAL);
    }
    CHECK_EQ_U64(test, HOUSE_FOREIGN_NOTIFY_RAISE, 61457);
    CHECK(test, evcat_entry(&house_foreign, HOUSE_FOREIGN_NOTIFY_RAISE + 1) == NULL);
}

static void t_the_layout_holds_and_the_lock_matches(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&house_foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&house_foreign, house_foreign_lock, house_foreign_lock_len, &lock), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

CTEST_SUITE("house_foreign_lock",
            {"the_catalog_lists_the_owner_entries_in_order", t_the_catalog_lists_the_owner_entries_in_order},
            {"the_layout_holds_and_the_lock_matches", t_the_layout_holds_and_the_lock_matches})
