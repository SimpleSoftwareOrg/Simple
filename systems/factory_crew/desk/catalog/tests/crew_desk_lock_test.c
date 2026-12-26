#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/desk/catalog/crew_desk_catalog.h"
#include "systems/factory_crew/desk/catalog/crew_desk_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= crew_desk_lock_len; position++) {
        bool starts_line = position == 0 || crew_desk_lock[position - 1] == '\n';
        if (starts_line && memcmp(crew_desk_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_crew_desk_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&crew_desk_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_crew_desk_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&crew_desk_catalog, crew_desk_lock, crew_desk_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_crew_desk_lock_names_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, crew_desk_catalog.entry_count, 15);
    CHECK_EQ_U64(test, count_lines("lock 1 crew.desk 4\n"), 1);
    for (uint16_t index = 0; index < crew_desk_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, crew_desk_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 15 "), 1);
}

static void t_kinds_are_the_places_in_the_catalog(ctest_t *test) {
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_OPENED) == &crew_chat_opened_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_SAID) == &crew_chat_said_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_ANSWER_WANTED) == &crew_chat_answer_wanted_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_ANSWERED) == &crew_chat_answered_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_UNANSWERED) == &crew_chat_unanswered_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_PACKED) == &crew_chat_packed_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_CHAT_CLOSED) == &crew_chat_closed_entry);
}

static void t_the_finished_entries_this_part_needs_are_listed(ctest_t *test) {
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_CLOCK_WAKE) == &clock_wake_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_IO_BLOB_PART) == &io_blob_part_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_IO_BLOB_CLOSE) == &io_blob_close_entry);
    CHECK(test, evcat_entry(&crew_desk_catalog, CREW_KIND_DESK_IO_BLOB_STORED) == &io_blob_stored_entry);
}

CTEST_SUITE("crew_desk_lock",
            {"crew_desk_catalog_layout_holds", t_crew_desk_catalog_layout_holds},
            {"crew_desk_lock_matches_catalog", t_crew_desk_lock_matches_catalog},
            {"crew_desk_lock_names_each_entry_once", t_crew_desk_lock_names_each_entry_once},
            {"kinds_are_the_places_in_the_catalog", t_kinds_are_the_places_in_the_catalog},
            {"the_finished_entries_this_part_needs_are_listed", t_the_finished_entries_this_part_needs_are_listed})
