#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"
#include "systems/factory_crew/talk/catalog/crew_talk_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= crew_talk_lock_len; position++) {
        bool starts_line = position == 0 || crew_talk_lock[position - 1] == '\n';
        if (starts_line && memcmp(crew_talk_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_crew_talk_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&crew_talk_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_crew_talk_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&crew_talk_catalog, crew_talk_lock, crew_talk_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_crew_talk_lock_names_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, crew_talk_catalog.entry_count, 9);
    CHECK_EQ_U64(test, count_lines("lock 1 crew.talk 2\n"), 1);
    for (uint16_t index = 0; index < crew_talk_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, crew_talk_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 9 "), 1);
}

static void t_kinds_are_the_places_in_the_catalog(ctest_t *test) {
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_SAID) == &crew_talk_said_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_REFUSED) == &crew_talk_refused_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_GIVEN) == &crew_talk_given_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_ANSWERED) == &crew_talk_answered_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_WAIT_ASKED) == &crew_wait_asked_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_WAIT_OVER) == &crew_wait_over_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TOOL_CALLED) == &crew_tool_called_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&crew_talk_catalog, CREW_KIND_TALK_CLOCK_WAKE) == &clock_wake_entry);
}

CTEST_SUITE("crew_talk_lock",
            {"crew_talk_catalog_layout_holds", t_crew_talk_catalog_layout_holds},
            {"crew_talk_lock_matches_catalog", t_crew_talk_lock_matches_catalog},
            {"crew_talk_lock_names_each_entry_once", t_crew_talk_lock_names_each_entry_once},
            {"kinds_are_the_places_in_the_catalog", t_kinds_are_the_places_in_the_catalog})
