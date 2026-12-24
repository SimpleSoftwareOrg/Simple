#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/members/catalog/members_lock.h"
#include "lib/rt/evcat/evcat.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= members_lock_len; position++) {
        bool starts_line = position == 0 || members_lock[position - 1] == '\n';
        if (starts_line && memcmp(members_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_members_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&people_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_members_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&people_library, members_lock, members_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_members_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 members library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 members.owners_set "), 1);
    CHECK_EQ_U64(test, count_lines("1 members.owner_accepted "), 1);
    CHECK_EQ_U64(test, count_lines("2 members.person_added "), 1);
    CHECK_EQ_U64(test, count_lines("3 members.person_removed "), 1);
    CHECK_EQ_U64(test, count_lines("4 members.team_joined "), 1);
    CHECK_EQ_U64(test, count_lines("5 members.team_left "), 1);
    CHECK_EQ_U64(test, count_lines("6 members.invite_made "), 1);
    CHECK_EQ_U64(test, count_lines("7 members.invite_ended "), 1);
    CHECK_EQ_U64(test, count_lines("8 members.person_sealed "), 1);
    CHECK_EQ_U64(test, count_lines("9 members.invite_sealed "), 1);
    CHECK_EQ_U64(test, count_lines("head 10 "), 1);
}

CTEST_SUITE("members_lock",
            {"members_catalog_layout_holds", t_members_catalog_layout_holds},
            {"members_lock_matches_catalog", t_members_lock_matches_catalog},
            {"members_lock_names_the_library_and_each_entry_once", t_members_lock_names_the_library_and_each_entry_once})
