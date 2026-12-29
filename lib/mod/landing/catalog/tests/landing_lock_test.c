#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/landing/catalog/landing_lock.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"
#include "lib/rt/evcat/evcat.h"

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static size_t count_lines(const char *start) {
    size_t found = 0;
    core_str_t line;
    core_str_t rest = {(const char *)landing_lock, landing_lock_len};
    while (core_str_split_once(rest, word("\n"), &line, &rest)) found += core_str_starts_with(line, word(start));
    return found;
}

static void t_landing_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&landing_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_landing_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&landing_library, landing_lock, landing_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_landing_lock_names_each_entry_in_its_place(ctest_t *test) {
    core_str_t line;
    core_str_t rest = {(const char *)landing_lock, landing_lock_len};
    uint64_t next = 0;
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        core_str_t number;
        core_str_t name;
        uint64_t place = 0;
        (void)core_str_split_once(line, word(" "), &number, &name);
        if (!core_parse_u64(number, &place) || next == LANDING_KIT_ENTRIES) continue;
        (void)core_str_split_once(name, word(" "), &name, NULL);
        CHECK_EQ_U64(test, place, next);
        CHECK(test, core_str_eq(name, word(landing_library.entries[next]->name)));
        next++;
    }
    CHECK_EQ_U64(test, next, LANDING_KIT_ENTRIES);
}

static void t_landing_is_a_library_of_33_entries(ctest_t *test) {
    CHECK_EQ_STR(test, landing_library.name, "landing");
    CHECK_EQ_U64(test, landing_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, landing_library.entry_count, LANDING_KIT_ENTRIES);
    CHECK_EQ_U64(test, landing_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 landing library"), 1);
    CHECK_EQ_U64(test, count_lines("head 33 "), 1);
}

CTEST_SUITE("landing_lock",
            {"landing_catalog_layout_holds", t_landing_catalog_layout_holds},
            {"landing_lock_matches_catalog", t_landing_lock_matches_catalog},
            {"landing_lock_names_each_entry_in_its_place", t_landing_lock_names_each_entry_in_its_place},
            {"landing_is_a_library_of_33_entries", t_landing_is_a_library_of_33_entries})
