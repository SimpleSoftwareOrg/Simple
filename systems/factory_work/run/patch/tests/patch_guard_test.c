#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

static const char LIST[] = "# path\thow to compare\n"
                           "tools/scopes.toml\ttoml_lists limits.checked=shut\n"
                           "tools/debt/known.tsv\tlines_open numbers=1,2\n"
                           "tools/debt\tsealed\n"
                           "tools/ci\tnew_way\n"
                           "gate\tjudge";

static patch_guard_sum sum;

static bool reads(const char *rows, const char *want) {
    patch_guard_ask ask = {.rows = rows, .rows_len = strlen(rows), .list = LIST, .list_len = sizeof LIST - 1u, .file_count = 1};
    patch_guard(&ask, &sum);
    return sum.rows_bytes == strlen(want) && memcmp(sum.rows, want, sum.rows_bytes) == 0;
}

static void t_a_change_of_a_list_asks_two_readers(ctest_t *test) {
    CHECK(test, reads("M 1 0 lib/one.c\nM 3 1 tools/scopes.toml\n", "readers tools/scopes.toml\n"));
    CHECK_EQ_U64(test, sum.files, 1);
}

static void t_other_files_ask_nobody(ctest_t *test) {
    CHECK(test, reads("M 1 0 lib/one.c\nA 3 0 tools/scopes.toml.md\nA+x 3 0 tools/cicd/a.sh\nD 0 3 lib/tools/ci/a.sh\n", ""));
    CHECK_EQ_U64(test, sum.files, 0);
    CHECK(test, reads("", ""));
    CHECK_EQ_U64(test, sum.unread_files, 1);
}

static void t_the_worst_line_counts(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/debt/known.tsv\nD 0 9 tools/debt/check.py\n", "owner tools/debt/known.tsv\nowner tools/debt/check.py\n"));
}

static void t_a_way_that_is_not_known_asks_the_owner(ctest_t *test) {
    CHECK(test, reads("A+x 12 0 tools/ci/run.sh\nM 1 1 gate/gate.bzl\n", "owner tools/ci/run.sh\nowner gate/gate.bzl\n"));
}

static void t_the_list_itself_is_protected(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/guard/files.tsv\n", "readers tools/guard/files.tsv\n"));
}

static void t_the_files_of_the_owner_come_first(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/scopes.toml\nM 1 0 tools/ci/run.sh\n", "owner tools/ci/run.sh\nreaders tools/scopes.toml\n"));
    CHECK_EQ_U64(test, sum.files, 2);
    CHECK_EQ_U64(test, sum.owner_files, 1);
    CHECK_EQ_U64(test, sum.unread_files, 0);
}

static uint32_t owned(const char *list, const char *rows) {
    patch_guard_ask ask = {.rows = rows, .rows_len = strlen(rows), .list = list, .list_len = strlen(list), .file_count = 1};
    patch_guard(&ask, &sum);
    return sum.owner_files;
}

static void t_a_folder_may_end_with_a_slash(ctest_t *test) {
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci/run.sh\n"), 1);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/cicd/run.sh\n"), 0);
    CHECK_EQ_U64(test, owned("/\tsealed\n", "M 1 0 tools/ci/run.sh\n"), 0);
}

static void t_a_line_that_cannot_be_read_asks_the_owner_for_everything(ctest_t *test) {
    CHECK_EQ_U64(test, owned("tools/ci sealed\n", "M 1 0 lib/one.c\n"), 1);
    CHECK_EQ_U64(test, owned("# tools/ci sealed\n\n", "M 1 0 lib/one.c\n"), 0);
}

static void t_rows_that_do_not_fit_are_counted(ctest_t *test) {
    static char rows[PATCH_ROWS_BYTES];
    static const char row[] = "M 1 0 tools/ci/a_long_name_of_a_file_in_a_folder.sh\n";
    size_t used = 0;
    for (uint32_t index = 0; index < PATCH_FILES_MAX; index++) {
        memcpy(rows + used, row, sizeof row);
        used += sizeof row - 1u;
    }
    CHECK(test, !reads(rows, ""));
    CHECK_EQ_U64(test, sum.files, PATCH_FILES_MAX);
    CHECK(test, sum.rows_bytes <= sizeof sum.rows && sum.rows[sum.rows_bytes - 1u] == '\n');
}

CTEST_SUITE("patch_guard",
            {"a_change_of_a_list_asks_two_readers", t_a_change_of_a_list_asks_two_readers},
            {"other_files_ask_nobody", t_other_files_ask_nobody},
            {"the_worst_line_counts", t_the_worst_line_counts},
            {"a_way_that_is_not_known_asks_the_owner", t_a_way_that_is_not_known_asks_the_owner},
            {"the_list_itself_is_protected", t_the_list_itself_is_protected},
            {"the_files_of_the_owner_come_first", t_the_files_of_the_owner_come_first},
            {"a_folder_may_end_with_a_slash", t_a_folder_may_end_with_a_slash},
            {"a_line_that_cannot_be_read_asks_the_owner_for_everything", t_a_line_that_cannot_be_read_asks_the_owner_for_everything},
            {"rows_that_do_not_fit_are_counted", t_rows_that_do_not_fit_are_counted})
