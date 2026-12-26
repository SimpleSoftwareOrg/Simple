#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_catalog.h"
#include "lib/mod/worktree/catalog/worktree_lock.h"
#include "lib/rt/evcat/evcat.h"

static const char *const names[] = {
    "worktree.version_read",
    "worktree.opened",
    "worktree.scope_asked",
    "worktree.scope_changed",
    "worktree.edited",
    "worktree.row_said",
    "worktree.moved",
    "worktree.edit_judged",
    "worktree.fitted",
    "worktree.called",
    "worktree.answered",
    "worktree.done_said",
    "worktree.offered",
    "worktree.line_seen",
    "worktree.closed",
    "worktree.quiet",
    "worktree.stopped",
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= worktree_lock_len; position++) {
        bool starts_line = position == 0 || worktree_lock[position - 1] == '\n';
        if (starts_line && memcmp(worktree_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_worktree_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&worktree_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_worktree_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&worktree_library, worktree_lock, worktree_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_worktree_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_STR(test, worktree_library.name, "worktree");
    CHECK_EQ_U64(test, worktree_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, worktree_library.entry_count, 17);
    CHECK_EQ_U64(test, worktree_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 worktree library\n"), 1);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, snprintf(line, sizeof line, "%zu %s ", index, names[index]) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("range "), 184);
    CHECK_EQ_U64(test, count_lines("head 17 "), 1);
}

CTEST_SUITE("worktree_lock",
            {"worktree_catalog_layout_holds", t_worktree_catalog_layout_holds},
            {"worktree_lock_matches_catalog", t_worktree_lock_matches_catalog},
            {"worktree_lock_names_the_library_and_each_entry_once", t_worktree_lock_names_the_library_and_each_entry_once})
