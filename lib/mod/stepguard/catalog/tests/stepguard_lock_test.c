#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/catalog/stepguard_catalog.h"
#include "lib/mod/stepguard/catalog/stepguard_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= stepguard_lock_len; position++) {
        bool starts_line = position == 0 || stepguard_lock[position - 1] == '\n';
        if (starts_line && memcmp(stepguard_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_the_catalog_keeps_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&stepguard_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_the_lock_matches_the_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&stepguard_library, stepguard_lock, stepguard_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_names_both_entries_and_their_ranges(ctest_t *test) {
    CHECK_EQ_STR(test, stepguard_library.name, "stepguard");
    CHECK_EQ_U64(test, stepguard_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, stepguard_library.entry_count, 2);
    CHECK_EQ_U64(test, count_lines("lock 1 stepguard library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 stepguard.many "), 1);
    CHECK_EQ_U64(test, count_lines("1 stepguard.quiet "), 1);
    CHECK_EQ_U64(test, count_lines("head 2 "), 1);
    CHECK_EQ_U64(test, count_lines("range field system 0 16\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field spare_code 0 0\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field spare 0 0\n"), 1);
    CHECK_EQ_U64(test, count_lines("range "), 5);
}

CTEST_SUITE("stepguard_lock",
            {"the_catalog_keeps_the_layout_rules", t_the_catalog_keeps_the_layout_rules},
            {"the_lock_matches_the_catalog", t_the_lock_matches_the_catalog},
            {"the_lock_names_both_entries_and_their_ranges", t_the_lock_names_both_entries_and_their_ranges})
