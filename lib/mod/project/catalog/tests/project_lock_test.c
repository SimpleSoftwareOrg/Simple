#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/project_catalog.h"
#include "lib/mod/project/catalog/project_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= project_lock_len; position++) {
        bool starts_line = position == 0 || project_lock[position - 1] == '\n';
        if (starts_line && memcmp(project_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_project_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&project_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_project_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&project_library, project_lock, project_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_project_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 project library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 project.set "), 1);
    CHECK_EQ_U64(test, count_lines("1 project.held "), 1);
    CHECK_EQ_U64(test, count_lines("head 2 "), 1);
}

CTEST_SUITE("project_lock",
            {"project_catalog_layout_holds", t_project_catalog_layout_holds},
            {"project_lock_matches_catalog", t_project_lock_matches_catalog},
            {"project_lock_names_the_library_and_each_entry_once", t_project_lock_names_the_library_and_each_entry_once})
