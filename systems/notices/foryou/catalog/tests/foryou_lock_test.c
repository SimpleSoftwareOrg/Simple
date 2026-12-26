#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/catalog/foryou_catalog.h"
#include "systems/notices/foryou/catalog/foryou_lock.h"

enum { LINE_ROOM = 96 };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= foryou_lock_len; position++) {
        bool starts_line = position == 0 || foryou_lock[position - 1] == '\n';
        if (starts_line && memcmp(foryou_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_foryou_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&foryou_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_foryou_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&foryou_catalog, foryou_lock, foryou_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_foryou_lock_names_each_entry_once(ctest_t *test) {
    char line[LINE_ROOM];
    CHECK_EQ_U64(test, count_lines("lock 1 notices.foryou 1\n"), 1);
    for (uint16_t index = 0; index < foryou_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, foryou_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 31 "), 1);
}

static void t_foryou_lock_misses_a_removed_entry(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = foryou_catalog;
    shorter.entry_count--;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, foryou_lock, foryou_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("foryou_lock",
            {"foryou_catalog_layout_holds", t_foryou_catalog_layout_holds},
            {"foryou_lock_matches_catalog", t_foryou_lock_matches_catalog},
            {"foryou_lock_names_each_entry_once", t_foryou_lock_names_each_entry_once},
            {"foryou_lock_misses_a_removed_entry", t_foryou_lock_misses_a_removed_entry})
