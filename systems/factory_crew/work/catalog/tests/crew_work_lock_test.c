#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"
#include "systems/factory_crew/work/catalog/crew_work_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= crew_work_lock_len; position++) {
        bool starts_line = position == 0 || crew_work_lock[position - 1] == '\n';
        if (starts_line && memcmp(crew_work_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_crew_work_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&crew_work_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_crew_work_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&crew_work_catalog, crew_work_lock, crew_work_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_crew_work_lock_names_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, crew_work_catalog.entry_count, 39);
    CHECK_EQ_U64(test, count_lines("lock 1 crew.work 1\n"), 1);
    for (uint16_t index = 0; index < crew_work_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, crew_work_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 39 "), 1);
}

static void t_kinds_are_the_places_in_the_catalog(ctest_t *test) {
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_ASKED) == &crew_asked_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_PURSE_SET) == &crew_purse_set_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_SEAT_GIVEN) == &crew_seat_given_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_BRIEF_GIVEN) == &crew_brief_given_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_PROC_START_WANTED) == &proc_start_wanted_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_IO_BLOB_STORED) == &io_blob_stored_entry);
    CHECK(test, evcat_entry(&crew_work_catalog, CREW_KIND_CLOCK_WAKE) == &clock_wake_entry);
}

CTEST_SUITE("crew_work_lock",
            {"crew_work_catalog_layout_holds", t_crew_work_catalog_layout_holds},
            {"crew_work_lock_matches_catalog", t_crew_work_lock_matches_catalog},
            {"crew_work_lock_names_each_entry_once", t_crew_work_lock_names_each_entry_once},
            {"kinds_are_the_places_in_the_catalog", t_kinds_are_the_places_in_the_catalog})
