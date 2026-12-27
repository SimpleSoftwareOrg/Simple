#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

enum { READER_FILES = 60, LONG_FILES = 45, LONG_PATH = 200, PATCH_BYTES = 65536 };

static const char LIST[] = "# path\thow to compare\n"
                           "tools/scopes.toml\ttoml_lists limits.checked=shut\n"
                           "tools/debt/known.tsv\tlines_open numbers=1,2\n"
                           "tools/debt\tsealed\n"
                           "tools/ci\tsealed\n"
                           "gate\tjudge\n";

static patch_guard_room room;
static const patch_guard_sum *const sum = &room.sum;

static bool reads(const char *rows, const char *want) {
    patch_guard_ask ask = {.rows = rows, .rows_len = strlen(rows), .list = LIST, .list_len = sizeof LIST - 1u, .file_count = 1};
    patch_guard(&ask, &room);
    return sum->rows_bytes == strlen(want) && memcmp(sum->rows, want, sum->rows_bytes) == 0;
}

static void t_a_change_of_a_list_asks_two_readers(ctest_t *test) {
    CHECK(test, reads("M 1 0 lib/one.c\nM 3 1 tools/scopes.toml\n", "readers tools/scopes.toml\n"));
    CHECK_EQ_U64(test, sum->files, 1);
}

static void t_other_files_ask_nobody(ctest_t *test) {
    CHECK(test, reads("M 1 0 lib/one.c\nA 3 0 tools/scopes.toml.md\nA+x 3 0 tools/cicd/a.sh\nD 0 3 lib/tools/ci/a.sh\n", ""));
    CHECK_EQ_U64(test, sum->files, 0);
    CHECK(test, reads("", ""));
    CHECK_EQ_U64(test, sum->unread_files, 1);
}

static void t_the_worst_line_counts(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/debt/known.tsv\nD 0 9 tools/debt/check.py\n", "owner tools/debt/known.tsv\nowner tools/debt/check.py\n"));
}

static uint32_t owned(const char *list, const char *rows) {
    patch_guard_ask ask = {.rows = rows, .rows_len = strlen(rows), .list = list, .list_len = strlen(list), .file_count = 1};
    patch_guard(&ask, &room);
    return sum->owner_files;
}

static void t_the_order_of_the_lines_does_not_matter(ctest_t *test) {
    static const char row[] = "M 1 0 tools/debt/known.tsv\n";
    CHECK_EQ_U64(test, owned("tools/debt\tsealed\ntools/debt/known.tsv\tlines_open\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt/known.tsv\tlines_open\ntools/debt\tsealed\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt\tsealed\ntools/debt/known.tsv\tlines_open\ntools/debt\tnumbers_max\n", row), 1);
    CHECK_EQ_U64(test, owned("tools/debt\tnumbers_max\ntools/debt/known.tsv\tlines_open\n", row), 0);
}

static void t_what_nobody_can_compare_asks_the_owner(ctest_t *test) {
    CHECK(test, reads("A+x 12 0 tools/ci/run.sh\nM 1 1 gate/gate.bzl\n", "owner tools/ci/run.sh\nowner gate/gate.bzl\n"));
}

static void t_the_list_itself_is_protected(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/guard/files.tsv\n", "readers tools/guard/files.tsv\n"));
}

static void t_the_files_of_the_owner_come_first(ctest_t *test) {
    CHECK(test, reads("M 1 0 tools/scopes.toml\nM 1 0 tools/ci/run.sh\n", "owner tools/ci/run.sh\nreaders tools/scopes.toml\n"));
    CHECK_EQ_U64(test, sum->files, 2);
    CHECK_EQ_U64(test, sum->owner_files, 1);
    CHECK_EQ_U64(test, sum->unread_files, 0);
}

static void t_a_folder_may_end_with_a_slash(ctest_t *test) {
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci/run.sh\n"), 1);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci\n"), 1);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/cicd/run.sh\n"), 0);
    CHECK_EQ_U64(test, owned("tools/ci/\tsealed\n", "M 1 0 tools/ci.sh\n"), 0);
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
    CHECK_EQ_U64(test, sum->files, READER_FILES + 1);
    CHECK_EQ_U64(test, sum->owner_files, 1);
    CHECK(test, memcmp(sum->rows, first, sizeof first - 1u) == 0);
}

typedef struct shared_case {
    const char *list;
    const char *row;
    const char *path;
    guardfiles_ask asks;
} shared_case;

static const shared_case shared[] = {
    {"a\tlines_open\n", "M 1 1 a\n", "a", GUARDFILES_ASK_TWO_READERS},
    {"a\tlines_open\n", "D 0 1 a\n", "a", GUARDFILES_ASK_OWNER},
    {"a\tlines_open\n", "A 1 0 a\n", "a", GUARDFILES_ASK_TWO_READERS},
    {"a\tlines_open\n", "M 1 1 b\n", "b", GUARDFILES_ASK_NOBODY},
    {"a/\tsealed\n", "M 1 1 a/b\n", "a/b", GUARDFILES_ASK_OWNER},
    {"a/\tsealed\n", "M 1 1 ab\n", "ab", GUARDFILES_ASK_NOBODY},
    {"a\tjudge\n", "M 1 1 a/b\n", "a/b", GUARDFILES_ASK_JUDGECHANGE},
    {"a\tnumbers_max\na\tsealed\n", "M 1 1 a\n", "a", GUARDFILES_ASK_OWNER},
    {"/a\tlines_open\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"a//c\tlines_open\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"../a\tlines_open\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"a\tno_such_way\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"a sealed\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"a\tlines_open", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"a\tlines_open words=0\n", "M 1 1 b\n", "b", GUARDFILES_ASK_OWNER},
    {"# a\tsealed\n\n", "M 1 1 a\n", "a", GUARDFILES_ASK_NOBODY},
    {"a\tsealed\n", "M 1 1 tools/guard/files.tsv\n", patch_guard_list_path, GUARDFILES_ASK_TWO_READERS},
    {"a\tsealed\n", "A 1 0 tools/guard/files.tsv\n", patch_guard_list_path, GUARDFILES_ASK_OWNER},
    {"a\tsealed\n", "D 0 1 tools/guard/files.tsv\n", patch_guard_list_path, GUARDFILES_ASK_OWNER},
    {"tools/guard\tsealed\n", "M 1 1 tools/guard/files.tsv\n", patch_guard_list_path, GUARDFILES_ASK_OWNER},
};

static guardfiles_ask judged(const shared_case *one) {
    static guardfiles_space space;
    const char *text = one->path == patch_guard_list_path ? one->list : "";
    guardfiles_answer answer;
    guardfiles_file whole = {.bytes = text, .size = strlen(text) & UINT32_MAX, .there = true};
    guardfiles_change change = {.path = core_str_from_cstr(one->path), .before = whole, .after = whole};
    guardfiles_input input = {.list_path = core_str_from_cstr(patch_guard_list_path), .changes = &change, .change_count = 1};
    input.list = (guardfiles_file){.bytes = one->list, .size = strlen(one->list) & UINT32_MAX, .there = true};
    if (one->row[0] == 'A') change.before.there = false;
    if (one->row[0] == 'D') change.after.there = false;
    return guardfiles_asks(guardfiles_judge(&space, &input, &answer));
}

static void t_the_same_list_is_judged_as_by_the_check(ctest_t *test) {
    for (size_t index = 0; index < sizeof shared / sizeof shared[0]; index++) {
        const shared_case *one = &shared[index];
        uint32_t owner = one->asks == GUARDFILES_ASK_OWNER || one->asks == GUARDFILES_ASK_JUDGECHANGE ? 1u : 0u;
        CHECK_EQ_U64(test, judged(one), one->asks);
        CHECK_EQ_U64(test, owned(one->list, one->row), owner);
        CHECK_EQ_U64(test, sum->files, one->asks == GUARDFILES_ASK_NOBODY ? 0u : 1u);
    }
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
    CHECK_EQ_U64(test, sum->files, PATCH_FILES_MAX);
    CHECK(test, sum->rows_bytes <= sizeof sum->rows && sum->rows[sum->rows_bytes - 1u] == '\n');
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
    patch_guard(&ask, &room);
    CHECK_EQ_U64(test, sum->files, 0);
    CHECK(test, sum->unread_files > 1u);
}

CTEST_SUITE("patch_guard",
            {"a_change_of_a_list_asks_two_readers", t_a_change_of_a_list_asks_two_readers},
            {"other_files_ask_nobody", t_other_files_ask_nobody},
            {"the_worst_line_counts", t_the_worst_line_counts},
            {"the_order_of_the_lines_does_not_matter", t_the_order_of_the_lines_does_not_matter},
            {"an_owner_s_file_behind_many_others_is_named_first", t_an_owner_s_file_behind_many_others_is_named_first},
            {"what_nobody_can_compare_asks_the_owner", t_what_nobody_can_compare_asks_the_owner},
            {"the_list_itself_is_protected", t_the_list_itself_is_protected},
            {"the_files_of_the_owner_come_first", t_the_files_of_the_owner_come_first},
            {"a_folder_may_end_with_a_slash", t_a_folder_may_end_with_a_slash},
            {"a_line_that_cannot_be_read_asks_the_owner_for_everything", t_a_line_that_cannot_be_read_asks_the_owner_for_everything},
            {"the_same_list_is_judged_as_by_the_check", t_the_same_list_is_judged_as_by_the_check},
            {"rows_that_do_not_fit_are_counted", t_rows_that_do_not_fit_are_counted},
            {"files_whose_rows_were_dropped_are_unread", t_files_whose_rows_were_dropped_are_unread})
