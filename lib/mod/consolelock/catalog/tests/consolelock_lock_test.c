#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/consolelock/catalog/consolelock_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t consolelock_lock_count(const char *line) {
    size_t found = 0u;
    size_t length = strlen(line);
    for (size_t pos = 0u; pos + length <= consolelock_lock_len; pos++) {
        bool starts = pos == 0u || consolelock_lock[pos - 1u] == '\n';
        if (starts && memcmp(consolelock_lock + pos, line, length) == 0) {
            found++;
        }
    }
    return found;
}

static void t_consolelock_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&consolelock_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_consolelock_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&consolelock_library, consolelock_lock, consolelock_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_consolelock_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, consolelock_library.name, "consolelock");
    CHECK_EQ_U64(test, consolelock_library.scope, 16u);
    CHECK_EQ_U64(test, consolelock_library.entry_count, 3u);
    CHECK_EQ_U64(test, consolelock_lock_count("lock 1 consolelock library\n"), 1u);
    CHECK_EQ_U64(test, consolelock_lock_count("0 consolelock.probe "), 1u);
    CHECK_EQ_U64(test, consolelock_lock_count("1 consolelock.locked "), 1u);
    CHECK_EQ_U64(test, consolelock_lock_count("2 consolelock.unlocked "), 1u);
    CHECK_EQ_U64(test, consolelock_lock_count("head 3 "), 1u);
}

CTEST_SUITE("consolelock_lock",
            {"consolelock_catalog_layout_holds", t_consolelock_catalog_layout_holds},
            {"consolelock_lock_matches_catalog", t_consolelock_lock_matches_catalog},
            {"consolelock_lock_names_every_entry_once", t_consolelock_lock_names_every_entry_once})
