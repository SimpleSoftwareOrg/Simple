#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/mod/measure/catalog/measure_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "measure.source",
    "measure.machine",
    "measure.step",
    "measure.wire",
    "measure.tap",
    "measure.visit",
    "measure.seen",
    "measure.trouble",
    "measure.count",
    "measure.lost",
    "measure.closed",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= measure_lock_len; position++) {
        bool starts_line = position == 0 || measure_lock[position - 1] == '\n';
        if (starts_line && memcmp(measure_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_measure_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&measure_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_measure_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&measure_library, measure_lock, measure_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_measure_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, measure_library.name, "measure");
    CHECK_EQ_U64(test, measure_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, measure_library.entry_count, 11);
    CHECK_EQ_U64(test, measure_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 measure library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 54);
    CHECK_EQ_U64(test, count_lines("head 11 "), 1);
}

CTEST_SUITE("measure_lock",
            {"measure_catalog_layout_holds", t_measure_catalog_layout_holds},
            {"measure_lock_matches_catalog", t_measure_lock_matches_catalog},
            {"measure_lock_names_the_library_and_each_entry_once", t_measure_lock_names_the_library_and_each_entry_once})
