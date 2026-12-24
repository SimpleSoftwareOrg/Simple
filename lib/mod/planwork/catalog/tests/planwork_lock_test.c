#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/planwork/catalog/planwork_catalog.h"
#include "lib/mod/planwork/catalog/planwork_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "planwork.work_asked",
    "planwork.work_answered",
    "planwork.work_withdrawn",
    "planwork.job_shared",
    "planwork.limits_set",
    "planwork.capacity_judged",
    "planwork.work_used",
    "planwork.work_waits",
    "planwork.day_planned",
    "planwork.piece_opened",
    "planwork.piece_used",
    "planwork.piece_judged",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= planwork_lock_len; position++) {
        bool starts_line = position == 0 || planwork_lock[position - 1] == '\n';
        if (starts_line && memcmp(planwork_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_planwork_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&planwork_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_planwork_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&planwork_library, planwork_lock, planwork_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_planwork_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, planwork_library.name, "planwork");
    CHECK_EQ_U64(test, planwork_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, planwork_library.entry_count, 12);
    CHECK_EQ_U64(test, planwork_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 planwork library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 55);
    CHECK_EQ_U64(test, count_lines("head 12 "), 1);
}

CTEST_SUITE("planwork_lock",
            {"planwork_catalog_layout_holds", t_planwork_catalog_layout_holds},
            {"planwork_lock_matches_catalog", t_planwork_lock_matches_catalog},
            {"planwork_lock_names_the_library_and_each_entry_once", t_planwork_lock_names_the_library_and_each_entry_once})
