#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/catalog/relbook_catalog.h"
#include "lib/mod/relbook/catalog/relbook_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const lines[] = {
    "lock 1 relbook library\n", "0 relbook.ordered ",  "1 relbook.person_found ", "2 relbook.copy_ready ",      "3 relbook.moved ",
    "4 relbook.yes_wanted ",    "5 relbook.agreed ",   "6 relbook.stop_asked ",   "7 relbook.differed ",        "8 relbook.stopped ",
    "9 relbook.ended ",         "10 relbook.frozen ",  "11 relbook.figures_wanted ", "12 relbook.figures ",     "13 relbook.found_live ",
    "head 14 "};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= relbook_lock_len; position++) {
        bool starts_line = position == 0 || relbook_lock[position - 1] == '\n';
        if (starts_line && memcmp(relbook_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_release_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&release_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_release_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&release_library, relbook_lock, relbook_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_release_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) CHECK_EQ_U64(test, count_lines(lines[index]), 1);
}

CTEST_SUITE("relbook_lock", {"release_catalog_layout_holds", t_release_catalog_layout_holds},
            {"release_lock_matches_catalog", t_release_lock_matches_catalog},
            {"release_lock_names_the_library_and_each_entry_once", t_release_lock_names_the_library_and_each_entry_once})
