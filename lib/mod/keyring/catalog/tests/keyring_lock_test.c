#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/keyring/catalog/keyring_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= keyring_lock_len; position++) {
        bool starts_line = position == 0 || keyring_lock[position - 1] == '\n';
        if (starts_line && memcmp(keyring_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_keyring_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&keyring_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_keyring_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&keyring_library, keyring_lock, keyring_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_keyring_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 keyring library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 keyring.key_changed "), 1);
    CHECK_EQ_U64(test, count_lines("1 keyring.key_used "), 1);
    CHECK_EQ_U64(test, count_lines("2 keyring.key_stale "), 1);
    CHECK_EQ_U64(test, count_lines("3 keyring.opener_asked "), 1);
    CHECK_EQ_U64(test, count_lines("4 keyring.opener_added "), 1);
    CHECK_EQ_U64(test, count_lines("5 keyring.opener_removed "), 1);
    CHECK_EQ_U64(test, count_lines("6 keyring.book_lock_wanted "), 1);
    CHECK_EQ_U64(test, count_lines("7 keyring.book_locked "), 1);
    CHECK_EQ_U64(test, count_lines("8 keyring.book_not_locked "), 1);
    CHECK_EQ_U64(test, count_lines("9 keyring.book_copied "), 1);
    CHECK_EQ_U64(test, count_lines("head 10 "), 1);
}

CTEST_SUITE("keyring_lock",
            {"keyring_catalog_layout_holds", t_keyring_catalog_layout_holds},
            {"keyring_lock_matches_catalog", t_keyring_lock_matches_catalog},
            {"keyring_lock_names_the_library_and_each_entry_once", t_keyring_lock_names_the_library_and_each_entry_once})
