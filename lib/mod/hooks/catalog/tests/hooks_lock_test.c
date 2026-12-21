#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/hooks/catalog/hooks_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct hooks_catalog_range_expect_t {
    const char *line;
    size_t times;
} hooks_catalog_range_expect_t;

static const hooks_catalog_range_expect_t hooks_catalog_range_lines[] = {
    {"range field arrived_utc 0 9223372036854775807\n", 1},
    {"range field byte_count 0 1048576\n", 1},
    {"range field product 1 2\n", 1},
};

static size_t hooks_catalog_count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= hooks_lock_len; position++) {
        bool starts_line = position == 0 || hooks_lock[position - 1] == '\n';
        if (starts_line && memcmp(hooks_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void hooks_catalog_test_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&hooks_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void hooks_catalog_test_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&hooks_library, hooks_lock, hooks_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void hooks_catalog_test_lock_names_the_library_and_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, hooks_library.name, "hooks");
    CHECK_EQ_U64(test, hooks_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, hooks_library.entry_count, 1);
    CHECK_EQ_U64(test, hooks_library.library_count, 0);
    CHECK_EQ_U64(test, hooks_catalog_count_lines("lock 1 hooks library\n"), 1);
    CHECK_EQ_U64(test, hooks_catalog_count_lines("0 hooks.received "), 1);
    CHECK_EQ_U64(test, hooks_catalog_count_lines("head 1 "), 1);
}

static void hooks_catalog_test_lock_holds_every_range_line(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof hooks_catalog_range_lines / sizeof hooks_catalog_range_lines[0]; index++) {
        CHECK_EQ_U64(test, hooks_catalog_count_lines(hooks_catalog_range_lines[index].line),
                     hooks_catalog_range_lines[index].times);
        total += hooks_catalog_range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 3);
}

static void hooks_catalog_test_lock_head_is_the_chain(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&hooks_library, 0, first));
    CHECK(test, evcat_head(&hooks_library, 1, whole));
    CHECK(test, !evcat_head(&hooks_library, 2, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("hooks_catalog_lock",
            {"hooks_catalog_layout_holds", hooks_catalog_test_layout_holds},
            {"hooks_catalog_lock_matches_catalog", hooks_catalog_test_lock_matches_catalog},
            {"hooks_catalog_lock_names_the_library_and_entry_once", hooks_catalog_test_lock_names_the_library_and_entry_once},
            {"hooks_catalog_lock_holds_every_range_line", hooks_catalog_test_lock_holds_every_range_line},
            {"hooks_catalog_lock_head_is_the_chain", hooks_catalog_test_lock_head_is_the_chain})
