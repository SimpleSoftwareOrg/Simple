#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_checks/book/catalog/checks_book_catalog.h"
#include "systems/factory_checks/book/catalog/checks_book_lock.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

enum { LINE_ROOM = 96 };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= checks_book_lock_len; position++) {
        bool starts_line = position == 0 || checks_book_lock[position - 1] == '\n';
        if (starts_line && memcmp(checks_book_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_checks_book_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&checks_book_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_checks_book_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&checks_book_catalog, checks_book_lock, checks_book_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_checks_book_lock_names_each_entry_once(ctest_t *test) {
    char line[LINE_ROOM];
    CHECK_EQ_U64(test, checks_book_catalog.entry_count, 14);
    CHECK_EQ_U64(test, count_lines("lock 1 checks.book 1\n"), 1);
    for (uint16_t index = 0; index < checks_book_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, checks_book_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 14 "), 1);
}

static void t_kinds_are_the_places_in_the_catalog(ctest_t *test) {
    static const struct {
        uint16_t kind;
        uint16_t number;
        const ev_entry *entry;
    } kinds[] = {
        {CHECKS_KIND_KNOWN, 0, &book_known_entry},           {CHECKS_KIND_COUNTED, 1, &book_counted_entry},
        {CHECKS_KIND_MISSED, 2, &book_missed_entry},         {CHECKS_KIND_MOVED, 3, &book_moved_entry},
        {CHECKS_KIND_NOISY, 4, &book_noisy_entry},           {CHECKS_KIND_STAGE_SET, 5, &book_stage_set_entry},
        {CHECKS_KIND_CORNER, 6, &book_corner_entry},         {CHECKS_KIND_GONE, 7, &book_gone_entry},
        {CHECKS_KIND_HANDED, 8, &book_handed_entry},         {CHECKS_KIND_PART_TAKEN, 9, &book_part_taken_entry},
        {CHECKS_KIND_LIST_ANSWERED, 10, &book_list_answered_entry}, {CHECKS_KIND_LOOKED, 11, &book_looked_entry},
        {CHECKS_KIND_CLOCK_TICK, 12, &clock_tick_entry},     {CHECKS_KIND_CLOCK_WAKE, 13, &clock_wake_entry},
    };
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK_EQ_U64(test, kinds[index].kind, EV_SCOPE_KINDS + kinds[index].number);
        CHECK(test, evcat_entry(&checks_book_catalog, kinds[index].kind) == kinds[index].entry);
    }
}

CTEST_SUITE("book_lock",
            {"checks_book_catalog_layout_holds", t_checks_book_catalog_layout_holds},
            {"checks_book_lock_matches_catalog", t_checks_book_lock_matches_catalog},
            {"checks_book_lock_names_each_entry_once", t_checks_book_lock_names_each_entry_once},
            {"kinds_are_the_places_in_the_catalog", t_kinds_are_the_places_in_the_catalog})
