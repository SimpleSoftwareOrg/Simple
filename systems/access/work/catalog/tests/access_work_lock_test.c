#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/access/work/catalog/access_work_catalog.h"
#include "systems/access/work/catalog/access_work_lock.h"

enum { FIRST_KIND = 4096, FIVE_CATALOGS = 34, ALL_ENTRIES = 47 };

static const struct {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} kinds[] = {
    {ACCESS_KIND_MEMBERS_OWNERS_SET, 4096, &people_owners_set_entry},
    {ACCESS_KIND_MEMBERS_OWNER_ACCEPTED, 4097, &people_owner_accepted_entry},
    {ACCESS_KIND_MEMBERS_PERSON_ADDED, 4098, &people_person_added_entry},
    {ACCESS_KIND_MEMBERS_PERSON_REMOVED, 4099, &people_person_removed_entry},
    {ACCESS_KIND_MEMBERS_TEAM_JOINED, 4100, &people_team_joined_entry},
    {ACCESS_KIND_MEMBERS_TEAM_LEFT, 4101, &people_team_left_entry},
    {ACCESS_KIND_MEMBERS_INVITE_MADE, 4102, &people_invite_made_entry},
    {ACCESS_KIND_MEMBERS_INVITE_ENDED, 4103, &people_invite_ended_entry},
    {ACCESS_KIND_MEMBERS_PERSON_SEALED, 4104, &people_person_sealed_entry},
    {ACCESS_KIND_MEMBERS_INVITE_SEALED, 4105, &people_invite_sealed_entry},
    {ACCESS_KIND_PASSKEYS_ADDED, 4106, &passkeys_added_entry},
    {ACCESS_KIND_PASSKEYS_USED, 4107, &passkeys_used_entry},
    {ACCESS_KIND_PASSKEYS_REFUSED, 4108, &passkeys_refused_entry},
    {ACCESS_KIND_PASSKEYS_REMOVED, 4109, &passkeys_removed_entry},
    {ACCESS_KIND_PASSKEYS_SESSION_OPENED, 4110, &passkeys_session_opened_entry},
    {ACCESS_KIND_PASSKEYS_SESSION_KEPT, 4111, &passkeys_session_kept_entry},
    {ACCESS_KIND_PASSKEYS_SESSION_ENDED, 4112, &passkeys_session_ended_entry},
    {ACCESS_KIND_ACTS_ASKED, 4113, &acts_asked_entry},
    {ACCESS_KIND_ACTS_AGREED, 4114, &acts_agreed_entry},
    {ACCESS_KIND_ACTS_ENDED, 4115, &acts_ended_entry},
    {ACCESS_KIND_ACTS_ACCEPTED, 4116, &acts_accepted_entry},
    {ACCESS_KIND_ACTS_NOT_COUNTED, 4117, &acts_not_counted_entry},
    {ACCESS_KIND_KEYRING_KEY_CHANGED, 4118, &keyring_key_changed_entry},
    {ACCESS_KIND_KEYRING_KEY_USED, 4119, &keyring_key_used_entry},
    {ACCESS_KIND_KEYRING_KEY_STALE, 4120, &keyring_key_stale_entry},
    {ACCESS_KIND_KEYRING_OPENER_ASKED, 4121, &keyring_opener_asked_entry},
    {ACCESS_KIND_KEYRING_OPENER_ADDED, 4122, &keyring_opener_added_entry},
    {ACCESS_KIND_KEYRING_OPENER_REMOVED, 4123, &keyring_opener_removed_entry},
    {ACCESS_KIND_KEYRING_BOOK_LOCK_WANTED, 4124, &keyring_book_lock_wanted_entry},
    {ACCESS_KIND_KEYRING_BOOK_LOCKED, 4125, &keyring_book_locked_entry},
    {ACCESS_KIND_KEYRING_BOOK_NOT_LOCKED, 4126, &keyring_book_not_locked_entry},
    {ACCESS_KIND_KEYRING_BOOK_COPIED, 4127, &keyring_book_copied_entry},
    {ACCESS_KIND_LOOKS_ASKED, 4128, &looks_asked_entry},
    {ACCESS_KIND_LOOKS_NOTED, 4129, &looks_noted_entry},
    {ACCESS_KIND_CALLER_ASK, 4130, &caller_ask_entry},
    {ACCESS_KIND_CALLER_KNOWN, 4131, &caller_known_entry},
    {ACCESS_KIND_CALLER_GONE, 4132, &caller_gone_entry},
    {ACCESS_KIND_CALLER_REFUSED, 4133, &caller_refused_entry},
    {ACCESS_KIND_CALL_ASKED, 4134, &call_asked_entry},
    {ACCESS_KIND_CALL_REPLY, 4135, &call_reply_entry},
    {ACCESS_KIND_DECLARE_ROW, 4136, &declare_row_entry},
    {ACCESS_KIND_CLOCK_TICK, 4137, &clock_tick_entry},
    {ACCESS_KIND_CLOCK_WAKE, 4138, &clock_wake_entry},
    {ACCESS_KIND_CALLER_ASK_SEALED, 4139, &caller_ask_sealed_entry},
    {ACCESS_KIND_CALLER_KNOWN_SEALED, 4140, &caller_known_sealed_entry},
    {ACCESS_KIND_CALLER_REFUSED_SEALED, 4141, &caller_refused_sealed_entry},
    {ACCESS_KIND_WORK_ANSWERED, 4142, &access_answered_entry},
};

static const ev_catalog *const five[] = {&people_library, &passkeys_library, &acts_library, &keyring_library, &looks_library};

static size_t places_of(const ev_entry *entry) {
    size_t found = 0;
    for (size_t index = 0; index < access_work_catalog.entry_count; index++) {
        found += access_work_catalog.entries[index] == entry ? 1u : 0u;
    }
    return found;
}

static void t_access_work_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&access_work_catalog, &report), EVCAT_OK);
}

static void t_access_work_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&access_work_catalog, access_work_lock, access_work_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_every_entry_of_the_five_catalogs_has_a_number(ctest_t *test) {
    size_t entries = 0;
    for (size_t library = 0; library < sizeof five / sizeof five[0]; library++) {
        for (size_t index = 0; index < five[library]->entry_count; index++) {
            CHECK_EQ_STR(test, places_of(five[library]->entries[index]) == 1u ? "" : five[library]->entries[index]->name, "");
        }
        entries += five[library]->entry_count;
    }
    CHECK_EQ_U64(test, entries, FIVE_CATALOGS);
}

static void t_every_number_stays_what_it_is(ctest_t *test) {
    CHECK_EQ_U64(test, access_work_catalog.entry_count, ALL_ENTRIES);
    CHECK_EQ_U64(test, sizeof kinds / sizeof kinds[0], ALL_ENTRIES);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK_EQ_U64(test, kinds[index].kind, kinds[index].number);
        CHECK_EQ_U64(test, kinds[index].number, FIRST_KIND + index);
        CHECK(test, evcat_entry(&access_work_catalog, kinds[index].kind) == kinds[index].entry);
    }
    CHECK(test, evcat_entry(&access_work_catalog, FIRST_KIND + ALL_ENTRIES) == NULL);
}

static const ev_field *field_named(const ev_entry *entry, const char *name) {
    for (size_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return &entry->fields[index];
    }
    return NULL;
}

static void t_the_free_bytes_of_an_answer_can_grow(ctest_t *test) {
    const ev_field *spare = field_named(&access_answered_entry, "spare");
    CHECK(test, spare != NULL);
    if (spare == NULL) return;
    CHECK_EQ_I64(test, spare->role, EV_PLAIN);
    CHECK_EQ_I64(test, spare->scalar, EV_U32);
    CHECK_EQ_U64(test, spare->offset, ACCESS_ANSWERED_BYTES - sizeof(uint32_t));
    CHECK(test, spare->bounded);
    CHECK_EQ_I64(test, spare->low, 0);
    CHECK_EQ_I64(test, spare->high, 0);
}

CTEST_SUITE("access_work_lock",
            {"access_work_catalog_layout_holds", t_access_work_catalog_layout_holds},
            {"access_work_lock_matches_catalog", t_access_work_lock_matches_catalog},
            {"every_entry_of_the_five_catalogs_has_a_number", t_every_entry_of_the_five_catalogs_has_a_number},
            {"every_number_stays_what_it_is", t_every_number_stays_what_it_is},
            {"the_free_bytes_of_an_answer_can_grow", t_the_free_bytes_of_an_answer_can_grow})
