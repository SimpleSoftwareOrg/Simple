#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/docs/catalog/docs_catalog.h"
#include "lib/mod/docs/catalog/docs_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "docs.opened",
    "docs.version_set",
    "docs.state_set",
    "docs.linked",
    "docs.checked",
    "docs.doubted",
    "docs.left",
    "docs.text_wanted",
    "docs.text_taken",
    "docs.paper_agreed",
    "docs.paper_waits",
    "docs.item_closed",
    "docs.folders_landed",
    "docs.refused",
    "docs.version_wanted",
    "docs.changed",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= docs_lock_len; position++) {
        bool starts_line = position == 0 || docs_lock[position - 1] == '\n';
        if (starts_line && memcmp(docs_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_docs_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&docs_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_docs_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&docs_library, docs_lock, docs_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_docs_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, docs_library.name, "docs");
    CHECK_EQ_U64(test, docs_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, docs_library.entry_count, 16);
    CHECK_EQ_U64(test, docs_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 docs library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 230);
    CHECK_EQ_U64(test, count_lines("head 16 "), 1);
}

CTEST_SUITE("docs_lock",
            {"docs_catalog_layout_holds", t_docs_catalog_layout_holds},
            {"docs_lock_matches_catalog", t_docs_lock_matches_catalog},
            {"docs_lock_names_the_library_and_each_entry_once", t_docs_lock_names_the_library_and_each_entry_once})
