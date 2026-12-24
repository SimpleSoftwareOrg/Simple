#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "lib/mod/pageread/catalog/pageread_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t pageread_lock_count(const char *line) {
    size_t found = 0u;
    size_t length = strlen(line);
    for (size_t pos = 0u; pos + length <= pageread_lock_len; pos++) {
        bool starts = pos == 0u || pageread_lock[pos - 1u] == '\n';
        if (starts && memcmp(pageread_lock + pos, line, length) == 0) {
            found++;
        }
    }
    return found;
}

static void t_pageread_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&pageread_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_pageread_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&pageread_library, pageread_lock, pageread_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_pageread_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, pageread_library.name, "pageread");
    CHECK_EQ_U64(test, pageread_library.scope, 16u);
    CHECK_EQ_U64(test, pageread_library.entry_count, 3u);
    CHECK_EQ_U64(test, pageread_lock_count("lock 1 pageread library\n"), 1u);
    CHECK_EQ_U64(test, pageread_lock_count("0 pageread.wanted "), 1u);
    CHECK_EQ_U64(test, pageread_lock_count("1 pageread.done "), 1u);
    CHECK_EQ_U64(test, pageread_lock_count("2 pageread.cancel "), 1u);
    CHECK_EQ_U64(test, pageread_lock_count("head 3 "), 1u);
}

CTEST_SUITE("pageread_lock",
            {"pageread_catalog_layout_holds", t_pageread_catalog_layout_holds},
            {"pageread_lock_matches_catalog", t_pageread_lock_matches_catalog},
            {"pageread_lock_names_every_entry_once", t_pageread_lock_names_every_entry_once})
