#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/mod/ui/catalog/ui_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const range_lines[] = {
    "range field slot 0 3\n",
    "range field bytes 1 16384\n",
    "range field drop_bytes 0 16385\n",
    "range field reason 1 13\n",
    "range field person 1 4294967295\n",
    "range field slot 0 15\n",
    "range field way 1 2\n",
    "range field how 1 3\n",
    "range field spare_byte 0 0\n",
    "range field spare_word 0 0\n",
};

static const char *const shipped_lines[] = {
    "0 ui.opened 9a80168287a5127967f39c553c4721c04f66aa5be2af6dd960339f4bb5add8ee\nrange field slot 0 3\n",
    "1 ui.action e8cd0af2fe2158c9c00551fc688f1c73d47e3da9c6e55741092746ce89a88166\nrange field bytes 1 16384\n",
    "2 ui.closed 9fb308b7f727a1e30e301bccd680aa9ded7a4f19e1160bc5c1ec003272e43789\nrange field drop_bytes 0 16385\n",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= ui_lock_len; position++) {
        bool starts_line = position == 0 || ui_lock[position - 1] == '\n';
        if (starts_line && memcmp(ui_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_ui_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&ui_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_ui_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&ui_library, ui_lock, ui_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_ui_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, ui_library.name, "ui");
    CHECK_EQ_U64(test, ui_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, ui_library.entry_count, 4);
    CHECK_EQ_U64(test, ui_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 ui library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 ui.opened "), 1);
    CHECK_EQ_U64(test, count_lines("1 ui.action "), 1);
    CHECK_EQ_U64(test, count_lines("2 ui.closed "), 1);
    CHECK_EQ_U64(test, count_lines("3 ui.viewer "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

static void t_the_three_shipped_entries_keep_their_lines(ctest_t *test) {
    for (size_t index = 0; index < sizeof shipped_lines / sizeof shipped_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(shipped_lines[index]), 1);
    }
}

static void t_ui_lock_holds_every_range_line_once(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index]), 1);
        total += count_lines(range_lines[index]);
    }
    CHECK_EQ_U64(test, total, 10);
}

static void t_ui_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&ui_library, 0, first));
    CHECK(test, evcat_head(&ui_library, 4, whole));
    CHECK(test, !evcat_head(&ui_library, 5, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

CTEST_SUITE("ui_lock",
            {"ui_catalog_layout_holds", t_ui_catalog_layout_holds},
            {"ui_lock_matches_catalog", t_ui_lock_matches_catalog},
            {"ui_lock_names_the_library_and_each_entry_once", t_ui_lock_names_the_library_and_each_entry_once},
            {"the_three_shipped_entries_keep_their_lines", t_the_three_shipped_entries_keep_their_lines},
            {"ui_lock_holds_every_range_line_once", t_ui_lock_holds_every_range_line_once},
            {"ui_lock_head_is_the_chain_of_its_hashes", t_ui_lock_head_is_the_chain_of_its_hashes})
