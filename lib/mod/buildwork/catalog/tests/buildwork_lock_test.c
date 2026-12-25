#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"
#include "lib/mod/buildwork/catalog/buildwork_lock.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { LINE_ROOM = 160 };

static char line[LINE_ROOM];

static size_t count_lines(const char *text) {
    size_t found = 0;
    size_t length = strlen(text);
    for (size_t position = 0; position + length <= buildwork_lock_len; position++) {
        bool starts_line = position == 0 || buildwork_lock[position - 1] == '\n';
        if (starts_line && memcmp(buildwork_lock + position, text, length) == 0) found++;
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

static void t_buildwork_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&buildwork_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_buildwork_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&buildwork_library, buildwork_lock, buildwork_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_buildwork_lock_names_each_entry_in_its_place(ctest_t *test) {
    static const char *const places[BUILDWORK_KIT_ENTRIES] = {"0 ", "1 ", "2 ", "3 ", "4 ", "5 ", "6 ", "7 ", "8 ", "9 ", "10 ", "11 "};
    CHECK_EQ_STR(test, buildwork_library.name, "buildwork");
    CHECK_EQ_U64(test, buildwork_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, buildwork_library.entry_count, BUILDWORK_KIT_ENTRIES);
    CHECK_EQ_U64(test, buildwork_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 buildwork library\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 12 "), 1);
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        CHECK_EQ_U64(test, count_lines(joined(test, places[index], buildwork_kit_layouts[index].name)), 1);
    }
}

static size_t bounded_in(const buildwork_kit_field *fields, size_t count) {
    size_t bounded = 0;
    for (size_t index = 0; index < count; index++) {
        if (fields[index].bounded) bounded++;
    }
    return bounded;
}

static void t_buildwork_lock_holds_one_range_line_for_each_range(ctest_t *test) {
    size_t of_fields = 0;
    size_t of_rows = 0;
    for (size_t index = 0; index < BUILDWORK_KIT_ENTRIES; index++) {
        of_fields += bounded_in(buildwork_kit_layouts[index].fields, buildwork_kit_layouts[index].field_count);
        of_rows += bounded_in(buildwork_kit_layouts[index].row, buildwork_kit_layouts[index].row_count);
    }
    CHECK_EQ_U64(test, count_lines("range field "), of_fields);
    CHECK_EQ_U64(test, count_lines("range record "), of_rows);
}

CTEST_SUITE("buildwork_lock",
            {"buildwork_catalog_layout_holds", t_buildwork_catalog_layout_holds},
            {"buildwork_lock_matches_catalog", t_buildwork_lock_matches_catalog},
            {"buildwork_lock_names_each_entry_in_its_place", t_buildwork_lock_names_each_entry_in_its_place},
            {"buildwork_lock_holds_one_range_line_for_each_range", t_buildwork_lock_holds_one_range_line_for_each_range})
