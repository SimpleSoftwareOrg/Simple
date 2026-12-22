#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/foreign/posting_foreign_lock.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= posting_foreign_lock_len; position++) {
        bool starts_line = position == 0 || posting_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(posting_foreign_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool hash_line_holds(size_t index, const ev_entry *entry) {
    uint8_t hash[EVCAT_HASH_BYTES];
    char line[EVCAT_LOCK_LINE_BYTES];
    int used = snprintf(line, sizeof line, "%zu %s ", index, entry->name);
    if (!evcat_entry_hash(entry, hash)) return false;
    for (size_t byte = 0; byte < EVCAT_HASH_BYTES; byte++) {
        used += snprintf(line + used, sizeof line - (size_t)used, "%02x", hash[byte]);
    }
    snprintf(line + used, sizeof line - (size_t)used, "\n");
    return count_lines(line) == 1;
}

static void t_catalog_is_posting_foreign_scope_fifteen_fourteen_entries(ctest_t *test) {
    CHECK_EQ_STR(test, posting_foreign.name, "posting.foreign");
    CHECK_EQ_U64(test, posting_foreign.scope, 15);
    CHECK_EQ_U64(test, posting_foreign.entry_count, 14);
    CHECK_EQ_U64(test, posting_foreign.library_count, 0);
}

static void posting_foreign_check_ptrs(ctest_t *test, size_t start, const ev_entry *const *expected, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        CHECK(test, posting_foreign.entries[start + idx] == expected[idx]);
    }
}

static void t_lists_calendar_event_facts_by_pointer(ctest_t *test) {
    const ev_entry *const expected[14] = {
        &calendar_event_set_entry, &calendar_event_named_entry, &calendar_event_slugged_entry,
        &calendar_event_removed_entry, &calendar_event_content_set_entry, &calendar_event_tickets_set_entry,
        &calendar_event_images_set_entry, &call_request_7_entry, &endpoints_verdict_entry,
        &people_added_entry, &people_email_set_entry, &people_removed_entry, &people_owners_seeded_entry,
        &mail_waiting_for_posting_entry};
    posting_foreign_check_ptrs(test, 0u, expected, 14u);
}

static void t_kinds_numbered_from_foreign_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, 61440);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 61441);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 61442);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, 61443);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, 61444);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, 61445);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, 61446);
    CHECK_EQ_U64(test, POSTING_FOREIGN_CALL_REQUEST_7, 61447);
    CHECK_EQ_U64(test, POSTING_FOREIGN_ENDPOINTS_VERDICT, 61448);
    CHECK_EQ_U64(test, POSTING_FOREIGN_PEOPLE_ADDED, 61449);
    CHECK_EQ_U64(test, POSTING_FOREIGN_PEOPLE_EMAIL_SET, 61450);
    CHECK_EQ_U64(test, POSTING_FOREIGN_PEOPLE_REMOVED, 61451);
    CHECK_EQ_U64(test, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, 61452);
    CHECK_EQ_U64(test, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, 61453);
}

static void t_each_kind_resolves_and_crosses_border(ctest_t *test) {
    for (uint16_t index = 0; index < 14; index++) {
        const ev_entry *entry = evcat_entry(&posting_foreign, (uint16_t)(61440 + index));
        CHECK(test, entry == posting_foreign.entries[index]);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    }
    CHECK(test, evcat_entry(&posting_foreign, 61454) == NULL);
}

static void t_lock_names_catalog_entries_and_hashes(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 posting.foreign 15\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 14 "), 1);
    for (size_t idx = 0u; idx < 14u; idx++) {
        CHECK(test, hash_line_holds(idx, posting_foreign.entries[idx]));
    }
}

CTEST_SUITE("posting_foreign_entries",
            {"catalog_is_posting_foreign_scope_fifteen_fourteen_entries",
             t_catalog_is_posting_foreign_scope_fifteen_fourteen_entries},
            {"lists_calendar_event_facts_by_pointer", t_lists_calendar_event_facts_by_pointer},
            {"kinds_numbered_from_foreign_scope_base", t_kinds_numbered_from_foreign_scope_base},
            {"each_kind_resolves_and_crosses_border", t_each_kind_resolves_and_crosses_border},
            {"lock_names_catalog_entries_and_hashes", t_lock_names_catalog_entries_and_hashes})
