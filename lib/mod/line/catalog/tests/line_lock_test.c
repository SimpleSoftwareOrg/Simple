#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/line/catalog/line_catalog.h"
#include "lib/mod/line/catalog/line_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const entry_lines[] = {"lock 1 line library\n", "0 line.opened ", "1 line.in ",      "2 line.out ",
                                          "3 line.closed ",        "4 line.taken ",  "5 line.refused ", "head 6 "};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= line_lock_len; position++) {
        bool starts_line = position == 0 || line_lock[position - 1] == '\n';
        if (starts_line && memcmp(line_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_line_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&line_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_line_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&line_library, line_lock, line_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_line_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, line_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, line_library.entry_count, 6);
    for (size_t index = 0; index < sizeof entry_lines / sizeof entry_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(entry_lines[index]), 1);
    }
}

CTEST_SUITE("line_lock",
            {"line_catalog_layout_holds", t_line_catalog_layout_holds},
            {"line_lock_matches_catalog", t_line_lock_matches_catalog},
            {"line_lock_names_every_entry_once", t_line_lock_names_every_entry_once})
