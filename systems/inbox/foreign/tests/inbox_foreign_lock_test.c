#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/foreign/inbox_foreign_lock.h"

static const ev_entry *const inbox_foreign_listed[INBOX_FOREIGN_COUNT] = {
    &call_request_8_entry,
    &endpoints_verdict_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
};

static void t_inbox_foreign_lists_owner_entries_in_order(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_foreign.name, "inbox.foreign");
    CHECK_EQ_U64(test, inbox_foreign.scope, 15);
    CHECK_EQ_U64(test, inbox_foreign.entry_count, 7);
    CHECK_EQ_U64(test, INBOX_FOREIGN_CALL_REQUEST_8, 61440);
    CHECK_EQ_U64(test, INBOX_FOREIGN_ENDPOINTS_VERDICT, 61441);
    CHECK_EQ_U64(test, INBOX_FOREIGN_PEOPLE_ADDED, 61442);
    CHECK_EQ_U64(test, INBOX_FOREIGN_PEOPLE_NAMED, 61443);
    CHECK_EQ_U64(test, INBOX_FOREIGN_PEOPLE_EMAIL_SET, 61444);
    CHECK_EQ_U64(test, INBOX_FOREIGN_PEOPLE_REMOVED, 61445);
    CHECK_EQ_U64(test, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, 61446);
    for (uint16_t index = 0; index < INBOX_FOREIGN_COUNT; index++) {
        CHECK(test, inbox_foreign.entries[index] == inbox_foreign_listed[index]);
        CHECK(test, evcat_entry(&inbox_foreign, 61440 + index) == inbox_foreign_listed[index]);
        CHECK_EQ_I64(test, inbox_foreign_listed[index]->border, EV_EXTERNAL);
    }
    CHECK(test, evcat_entry(&inbox_foreign, 61447) == NULL);
}

static void t_inbox_foreign_layout_and_lock_match(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock;
    CHECK_EQ_I64(test, evcat_check(&inbox_foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(&inbox_foreign, inbox_foreign_lock, inbox_foreign_lock_len, &lock),
                 EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock.expected, "");
}

CTEST_SUITE("inbox_foreign_lock",
            {"inbox_foreign_lists_owner_entries_in_order", t_inbox_foreign_lists_owner_entries_in_order},
            {"inbox_foreign_layout_and_lock_match", t_inbox_foreign_layout_and_lock_match})
