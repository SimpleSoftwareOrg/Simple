#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/nodework/catalog/nodework_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "nodework.report",
    "nodework.want",
    "nodework.refused",
    "nodework.beat",
    "nodework.job_wanted",
    "nodework.node_changed",
    "nodework.look",
    "nodework.placed",
    "nodework.ended",
    "nodework.not_started",
    "nodework.job_dropped",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= nodework_lock_len; position++) {
        bool starts_line = position == 0 || nodework_lock[position - 1] == '\n';
        if (starts_line && memcmp(nodework_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_nodework_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&nodework_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_nodework_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&nodework_library, nodework_lock, nodework_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_nodework_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, nodework_library.name, "nodework");
    CHECK_EQ_U64(test, nodework_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, nodework_library.entry_count, 11);
    CHECK_EQ_U64(test, nodework_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 nodework library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 56);
    CHECK_EQ_U64(test, count_lines("head 11 "), 1);
}

CTEST_SUITE("nodework_lock",
            {"nodework_catalog_layout_holds", t_nodework_catalog_layout_holds},
            {"nodework_lock_matches_catalog", t_nodework_lock_matches_catalog},
            {"nodework_lock_names_the_library_and_each_entry_once", t_nodework_lock_names_the_library_and_each_entry_once})
