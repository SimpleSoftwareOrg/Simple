#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/mod/framecheck/catalog/framecheck_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t framecheck_lock_count(const char *line) {
    size_t found = 0u;
    size_t length = strlen(line);
    for (size_t pos = 0u; pos + length <= framecheck_lock_len; pos++) {
        bool starts = pos == 0u || framecheck_lock[pos - 1u] == '\n';
        if (starts && memcmp(framecheck_lock + pos, line, length) == 0) {
            found++;
        }
    }
    return found;
}

static void t_framecheck_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&framecheck_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_framecheck_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&framecheck_library, framecheck_lock, framecheck_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_framecheck_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, framecheck_library.name, "framecheck");
    CHECK_EQ_U64(test, framecheck_library.scope, 16u);
    CHECK_EQ_U64(test, framecheck_library.entry_count, 2u);
    CHECK_EQ_U64(test, framecheck_lock_count("lock 1 framecheck library\n"), 1u);
    CHECK_EQ_U64(test, framecheck_lock_count("0 framecheck.wanted "), 1u);
    CHECK_EQ_U64(test, framecheck_lock_count("1 framecheck.done "), 1u);
    CHECK_EQ_U64(test, framecheck_lock_count("head 2 "), 1u);
}

CTEST_SUITE("framecheck_lock",
            {"framecheck_catalog_layout_holds", t_framecheck_catalog_layout_holds},
            {"framecheck_lock_matches_catalog", t_framecheck_lock_matches_catalog},
            {"framecheck_lock_names_every_entry_once", t_framecheck_lock_names_every_entry_once})
