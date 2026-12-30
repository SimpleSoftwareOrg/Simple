#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/mod/notice/catalog/notice_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "notice.raise",
    "notice.over",
    "notice.answer",
    "notice.later",
    "notice.habits",
    "notice.repaired",
    "notice.kept",
    "notice.closed",
    "notice.refused",
    "notice.answered",
    "notice.look",
    "notice.handed",
    "notice.mistaken",
    "notice.send_wanted",
    "notice.sent",
    "notice.figures",
    "notice.report_made",
    "notice.day_spent",
    "notice.kind_held",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= notice_lock_len; position++) {
        bool starts_line = position == 0 || notice_lock[position - 1] == '\n';
        if (starts_line && memcmp(notice_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_notice_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&notice_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_notice_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&notice_library, notice_lock, notice_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_notice_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, notice_library.name, "notice");
    CHECK_EQ_U64(test, notice_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, notice_library.entry_count, 19);
    CHECK_EQ_U64(test, notice_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 notice library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 124);
    CHECK_EQ_U64(test, count_lines("head 19 "), 1);
}

CTEST_SUITE("notice_lock",
            {"notice_catalog_layout_holds", t_notice_catalog_layout_holds},
            {"notice_lock_matches_catalog", t_notice_lock_matches_catalog},
            {"notice_lock_names_the_library_and_each_entry_once", t_notice_lock_names_the_library_and_each_entry_once})
