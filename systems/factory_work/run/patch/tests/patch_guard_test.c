#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

enum { READER_FILES = 60, LONG_FILES = 45, LONG_PATH = 200, PATCH_BYTES = 65536 };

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

static uint32_t owned(const char *list, const char *rows) {
    patch_guard_ask ask = {.rows = rows, .rows_len = strlen(rows), .list = list, .list_len = strlen(list), .file_count = 1};
    patch_guard(&ask, &sum);
    return sum.owner_files;
}

static void t_the_order_of_the_lines_does_not_matter(ctest_t *test) {
    static const char row[] = "M 1 0 tools/debt/known.tsv\n";
    CHECK_EQ_U64(test, owned("tools/debt\tsealed\ntools/debt/known.tsv\tlines_open\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt/known.tsv\tlines_open\ntools/debt\tsealed\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt\tsealed\ntools/debt/known.tsv\tlines_open\ntools/debt\tnumbers_max\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt\tnumbers_max\ntools/debt/known.tsv\tlines_open\n", row), 0);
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

static void t_a_folder_may_end_with_a_slash(ctest_t *test) {
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci/run.sh\n"), 1);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci\n"), 1);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/cicd/run.sh\n"), 0);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci.sh\n"), 0);
    CHECK_EQ_U64(test, owned("/\tsealed\n", "M 1 0 tools/ci/run.sh\n"), 0);
}

static void t_a_line_that_cannot_be_read_asks_the_owner_for_everything(ctest_t *test) {
    CHECK_EQ_U64(test, owned("tools/ci sealed\n", "M 1 0 lib/one.c\n"), 1);
    CHECK_EQ_U64(test, owned("a\tlines_open\nbroken", "M 1 0 lib/one.c\n"), 1);
    CHECK_EQ_U64(test, owned("# tools/ci sealed\n\n", "M 1 0 lib/one.c\n"), 0);
}

static void t_an_owner_s_file_behind_many_others_is_named_first(ctest_t *test) {
    static char rows[PATCH_ROWS_BYTES];
    static const char row[] = "M 1 0 tools/scopes.toml/a_long_name_of_a_file_in_a_folder_number.sh\n";
    static const char last[] = "M 1 0 tools/ci/run.sh\n";
    static const char first[] = "owner tools/ci/run.sh\nreaders ";
    size_t used = 0;
    for (uint32_t index = 0; index < READER_FILES; index++) {
        memcpy(rows + used, row, sizeof row);
        used += sizeof row - 1u;
    }
    memcpy(rows + used, last, sizeof last);
    CHECK(test, !reads(rows, ""));
    CHECK_EQ_U64(test, sum.files, READER_FILES + 1);
    CHECK_EQ_U64(test, sum.owner_files, 1);
    CHECK(test, memcmp(sum.rows, first, sizeof first - 1u) == 0);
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

static size_t add_file(unsigned char *patch, size_t used, const char *path) {
    const char *const parts[] = {"diff --git a/", path, " b/", path, "\nnew file mode 100644\nindex 0000000..e69de29\n"};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        memcpy(patch + used, parts[index], strlen(parts[index]));
        used += strlen(parts[index]);
    }
    return used;
}

static void t_files_whose_rows_were_dropped_are_unread(ctest_t *test) {
    static unsigned char patch[PATCH_BYTES];
    static patch_sum whole;
    char path[LONG_PATH + 1] = "";
    size_t used = 0;
    patch_guard_ask ask = {.rows = whole.rows, .list = LIST, .list_len = sizeof LIST - 1u, .file_count = LONG_FILES + 1};
    memset(path, 'a', LONG_PATH);
    for (uint32_t index = 0; index < LONG_FILES; index++) {
        path[1] = "abcdefghij"[index / 10u];
        path[2] = "abcdefghij"[index % 10u];
        used = add_file(patch, used, path);
    }
    used = add_file(patch, used, "tools/ci/run.sh");
    CHECK_EQ_U64(test, patch_check(patch, used, &whole), PATCH_GOOD);
    CHECK_EQ_U64(test, whole.files, LONG_FILES + 1);
    ask.rows_len = whole.rows_bytes;
    patch_guard(&ask, &sum);
    CHECK_EQ_U64(test, sum.files, 0);
    CHECK(test, sum.unread_files > 1u);
}

CTEST_SUITE("patch_guard",
            {"a_change_of_a_list_asks_two_readers", t_a_change_of_a_list_asks_two_readers},
            {"other_files_ask_nobody", t_other_files_ask_nobody},
            {"the_worst_line_counts", t_the_worst_line_counts},
            {"the_order_of_the_lines_does_not_matter", t_the_order_of_the_lines_does_not_matter},
            {"an_owner_s_file_behind_many_others_is_named_first", t_an_owner_s_file_behind_many_others_is_named_first},
            {"a_way_that_is_not_known_asks_the_owner", t_a_way_that_is_not_known_asks_the_owner},
            {"the_list_itself_is_protected", t_the_list_itself_is_protected},
            {"the_files_of_the_owner_come_first", t_the_files_of_the_owner_come_first},
            {"a_folder_may_end_with_a_slash", t_a_folder_may_end_with_a_slash},
            {"a_line_that_cannot_be_read_asks_the_owner_for_everything", t_a_line_that_cannot_be_read_asks_the_owner_for_everything},
            {"rows_that_do_not_fit_are_counted", t_rows_that_do_not_fit_are_counted},
            {"files_whose_rows_were_dropped_are_unread", t_files_whose_rows_were_dropped_are_unread})
