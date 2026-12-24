#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= passkeys_lock_len; position++) {
        bool starts_line = position == 0 || passkeys_lock[position - 1] == '\n';
        if (starts_line && memcmp(passkeys_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_passkeys_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&passkeys_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_passkeys_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&passkeys_library, passkeys_lock, passkeys_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_passkeys_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 passkeys library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 passkeys.added "), 1);
    CHECK_EQ_U64(test, count_lines("1 passkeys.used "), 1);
    CHECK_EQ_U64(test, count_lines("2 passkeys.refused "), 1);
    CHECK_EQ_U64(test, count_lines("3 passkeys.removed "), 1);
    CHECK_EQ_U64(test, count_lines("4 passkeys.session_opened "), 1);
    CHECK_EQ_U64(test, count_lines("5 passkeys.session_kept "), 1);
    CHECK_EQ_U64(test, count_lines("6 passkeys.session_ended "), 1);
    CHECK_EQ_U64(test, count_lines("head 7 "), 1);
}

CTEST_SUITE("passkeys_lock",
            {"passkeys_catalog_layout_holds", t_passkeys_catalog_layout_holds},
            {"passkeys_lock_matches_catalog", t_passkeys_lock_matches_catalog},
            {"passkeys_lock_names_the_library_and_each_entry_once", t_passkeys_lock_names_the_library_and_each_entry_once})
