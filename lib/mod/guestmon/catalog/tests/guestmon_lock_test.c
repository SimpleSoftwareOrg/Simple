#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t guestmon_lock_count(const char *line) {
    size_t found = 0u;
    size_t length = strlen(line);
    for (size_t pos = 0u; pos + length <= guestmon_lock_len; pos++) {
        bool starts = pos == 0u || guestmon_lock[pos - 1u] == '\n';
        if (starts && memcmp(guestmon_lock + pos, line, length) == 0) {
            found++;
        }
    }
    return found;
}

static void t_guestmon_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&guestmon_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_guestmon_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&guestmon_library, guestmon_lock, guestmon_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_guestmon_lock_names_every_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, guestmon_library.name, "guestmon");
    CHECK_EQ_U64(test, guestmon_library.scope, 16u);
    CHECK_EQ_U64(test, guestmon_library.entry_count, 11u);
    CHECK_EQ_U64(test, guestmon_lock_count("lock 1 guestmon library\n"), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("0 guestmon.pointer_move "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("1 guestmon.button "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("2 guestmon.key "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("3 guestmon.screendump "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("4 guestmon.done "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("5 guestmon.shot_done "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("6 guestmon.failed "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("7 guestmon.up "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("8 guestmon.down "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("9 guestmon.vm_event "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("10 guestmon.release "), 1u);
    CHECK_EQ_U64(test, guestmon_lock_count("head 11 "), 1u);
}

CTEST_SUITE("guestmon_lock",
            {"guestmon_catalog_layout_holds", t_guestmon_catalog_layout_holds},
            {"guestmon_lock_matches_catalog", t_guestmon_lock_matches_catalog},
            {"guestmon_lock_names_every_entry_once", t_guestmon_lock_names_every_entry_once})
