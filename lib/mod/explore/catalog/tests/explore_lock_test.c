#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/mod/explore/catalog/explore_lock.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { LINE_ROOM = 160 };

static char line[LINE_ROOM];

static size_t count_lines(const char *text) {
    size_t found = 0;
    size_t length = strlen(text);
    for (size_t position = 0; position + length <= explore_lock_len; position++) {
        bool starts_line = position == 0 || explore_lock[position - 1] == '\n';
        if (starts_line && memcmp(explore_lock + position, text, length) == 0) found++;
    }
    return found;
}

static const char *joined(ctest_t *test, const char *first, const char *second) {
    size_t head = strlen(first);
    size_t rest = strlen(second);
    line[0] = '\0';
    CHECK(test, head + rest + 2 <= sizeof line);
    if (head + rest + 2 > sizeof line) return line;
    memcpy(line, first, head);
    memcpy(line + head, second, rest);
    memcpy(line + head + rest, " ", 2);
    return line;
}

static void t_explore_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&explore_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_explore_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&explore_library, explore_lock, explore_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_explore_lock_names_each_entry_in_its_place(ctest_t *test) {
    static const char *const places[EXPLORE_KIT_ENTRIES] = {"0 ", "1 ", "2 ", "3 ", "4 ", "5 ", "6 ", "7 ", "8 ", "9 ", "10 ", "11 ",
                                                          "12 ", "13 ", "14 ", "15 ", "16 ", "17 "};
    CHECK_EQ_STR(test, explore_library.name, "explore");
    CHECK_EQ_U64(test, explore_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, explore_library.entry_count, EXPLORE_KIT_ENTRIES);
    CHECK_EQ_U64(test, explore_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 explore library\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 18 "), 1);
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        CHECK_EQ_U64(test, count_lines(joined(test, places[index], explore_kit_layouts[index].name)), 1);
    }
}

static size_t bounded_in(const explore_kit_field *fields, size_t count) {
    size_t bounded = 0;
    for (size_t index = 0; index < count; index++) {
        if (fields[index].bounded) bounded++;
    }
    return bounded;
}

static void t_explore_lock_holds_one_range_line_for_each_range(ctest_t *test) {
    size_t of_fields = 0;
    size_t of_rows = 0;
    for (size_t index = 0; index < EXPLORE_KIT_ENTRIES; index++) {
        of_fields += bounded_in(explore_kit_layouts[index].fields, explore_kit_layouts[index].field_count);
        of_rows += bounded_in(explore_kit_layouts[index].row, explore_kit_layouts[index].row_count);
    }
    CHECK_EQ_U64(test, count_lines("range field "), of_fields);
    CHECK_EQ_U64(test, count_lines("range record "), of_rows);
}

CTEST_SUITE("explore_lock",
            {"explore_catalog_layout_holds", t_explore_catalog_layout_holds},
            {"explore_lock_matches_catalog", t_explore_lock_matches_catalog},
            {"explore_lock_names_each_entry_in_its_place", t_explore_lock_names_each_entry_in_its_place},
            {"explore_lock_holds_one_range_line_for_each_range", t_explore_lock_holds_one_range_line_for_each_range})
