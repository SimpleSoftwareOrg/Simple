#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/catalog/advicebook_catalog.h"
#include "lib/mod/advicebook/catalog/advicebook_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= advicebook_lock_len; position++) {
        bool starts_line = position == 0 || advicebook_lock[position - 1] == '\n';
        if (starts_line && memcmp(advicebook_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_advicebook_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&advicebook_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_advicebook_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&advicebook_library, advicebook_lock, advicebook_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_advicebook_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 advicebook library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 advicebook.found "), 1);
    CHECK_EQ_U64(test, count_lines("1 advicebook.made "), 1);
    CHECK_EQ_U64(test, count_lines("2 advicebook.answered "), 1);
    CHECK_EQ_U64(test, count_lines("3 advicebook.gone "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

CTEST_SUITE("advicebook_lock",
            {"advicebook_catalog_layout_holds", t_advicebook_catalog_layout_holds},
            {"advicebook_lock_matches_catalog", t_advicebook_lock_matches_catalog},
            {"advicebook_lock_names_the_library_and_each_entry_once", t_advicebook_lock_names_the_library_and_each_entry_once})
