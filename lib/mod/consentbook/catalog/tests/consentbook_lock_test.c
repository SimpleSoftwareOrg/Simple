#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/catalog/consentbook_catalog.h"
#include "lib/mod/consentbook/catalog/consentbook_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= consentbook_lock_len; position++) {
        bool starts_line = position == 0 || consentbook_lock[position - 1] == '\n';
        if (starts_line && memcmp(consentbook_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_consentbook_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&consentbook_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_consentbook_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&consentbook_library, consentbook_lock, consentbook_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_consentbook_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 consentbook library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 consentbook.wanted "), 1);
    CHECK_EQ_U64(test, count_lines("1 consentbook.answered "), 1);
    CHECK_EQ_U64(test, count_lines("2 consentbook.refused "), 1);
    CHECK_EQ_U64(test, count_lines("3 consentbook.switched "), 1);
    CHECK_EQ_U64(test, count_lines("4 consentbook.forgotten "), 1);
    CHECK_EQ_U64(test, count_lines("head 5 "), 1);
}

static void t_the_numbers_are_those_of_the_tickets(ctest_t *test) {
    CHECK(test, CONSENTBOOK_OFF == 0 && CONSENTBOOK_ASK == 1 && CONSENTBOOK_ON == 2);
    CHECK(test, CONSENTBOOK_STAFF == 1 && CONSENTBOOK_GUEST == 2);
    CHECK(test, CONSENTBOOK_USE == 1 && CONSENTBOOK_TAPS == 2);
}

CTEST_SUITE("consentbook_lock",
            {"consentbook_catalog_layout_holds", t_consentbook_catalog_layout_holds},
            {"consentbook_lock_matches_catalog", t_consentbook_lock_matches_catalog},
            {"consentbook_lock_names_the_library_and_each_entry_once", t_consentbook_lock_names_the_library_and_each_entry_once},
            {"the_numbers_are_those_of_the_tickets", t_the_numbers_are_those_of_the_tickets})
