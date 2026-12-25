#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/catalog/buslink_catalog.h"
#include "lib/mod/buslink/catalog/buslink_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= buslink_lock_len; position++) {
        bool starts_line = position == 0 || buslink_lock[position - 1] == '\n';
        if (starts_line && memcmp(buslink_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_the_catalog_keeps_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&buslink_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_the_lock_matches_the_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&buslink_library, buslink_lock, buslink_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_names_the_four_entries_and_their_ranges(ctest_t *test) {
    CHECK_EQ_STR(test, buslink_library.name, "buslink");
    CHECK_EQ_U64(test, buslink_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, buslink_library.entry_count, 4);
    CHECK_EQ_U64(test, count_lines("lock 1 buslink library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 buslink.arrived "), 1);
    CHECK_EQ_U64(test, count_lines("1 buslink.hole "), 1);
    CHECK_EQ_U64(test, count_lines("2 buslink.refused "), 1);
    CHECK_EQ_U64(test, count_lines("3 buslink.peer "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
    CHECK_EQ_U64(test, count_lines("range field bytes 0 65448\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field reason 1 255\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field state 1 255\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field spare 0 0\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field spare_bytes 0 0\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field spare_byte 0 0\n"), 1);
    CHECK_EQ_U64(test, count_lines("range "), 10);
}

CTEST_SUITE("buslink_lock",
            {"the_catalog_keeps_the_layout_rules", t_the_catalog_keeps_the_layout_rules},
            {"the_lock_matches_the_catalog", t_the_lock_matches_the_catalog},
            {"the_lock_names_the_four_entries_and_their_ranges", t_the_lock_names_the_four_entries_and_their_ranges})
