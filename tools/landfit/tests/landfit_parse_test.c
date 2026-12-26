#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/landfit.h"

static landfit_room g_room;
static landfit_folder_set g_dirs;
static landfit_folder_set g_buck;
static char g_folder_store[LANDFIT_FOLDER_BYTES];
static char g_many_paths[LANDFIT_PATH_STORE];
static char g_repo_in[GITRUN_PATH_BYTES + 2];
static char g_repo_out[GITRUN_PATH_BYTES + 1];

static void parses_commit_and_author(ctest_t *test) {
    static const char raw[] =
        "tree 1111111111111111111111111111111111111111\n"
        "parent 2222222222222222222222222222222222222222\n"
        "author Ann Example <ann@example.invalid> 1700000000 +0000\n"
        "committer Ann Example <ann@example.invalid> 1700000000 +0000\n\n"
        "Title\n\nBody\n";
    landfit_commit_info info;
    CHECK(test, landfit_parse_commit(core_str_from_cstr(raw), &info));
    CHECK_EQ_U64(test, info.parent_count, 1u);
    CHECK(test, core_str_eq(info.author_name, core_str_from_cstr("Ann Example")));
    CHECK(test, core_str_eq(info.author_email, core_str_from_cstr("ann@example.invalid")));
    CHECK(test, core_str_eq(info.message, core_str_from_cstr("Title\n\nBody\n")));
}

static void rejects_bad_commit(ctest_t *test) {
    landfit_commit_info info;
    CHECK(test, !landfit_parse_commit(core_str_from_cstr("author Ann <a@b> 0 +0000\n\nmsg\n"), &info));
    CHECK(test, !landfit_parse_commit(core_str_from_cstr("tree bad\n\nmsg\n"), &info));
    CHECK(test, !landfit_parse_commit(core_str_from_cstr("tree 1111111111111111111111111111111111111111\n"), &info));
}

static void parses_guard_answers(ctest_t *test) {
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("protected nobody\n")), LANDORDER_PROTECTED_NOBODY);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("ok\nprotected readers\n")), LANDORDER_PROTECTED_TWO_READERS);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("protected owner\n")), LANDORDER_PROTECTED_OWNER);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("protected judge\n")), LANDORDER_PROTECTED_JUDGE_ALONE);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("")), LANDORDER_PROTECTED_NOT_KNOWN);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("protected other\n")), LANDORDER_PROTECTED_NOT_KNOWN);
    CHECK_EQ_U64(test, landfit_parse_guard(core_str_from_cstr("protected nobody\nprotected owner\n")),
                 LANDORDER_PROTECTED_NOT_KNOWN);
}

static void detects_layout_locks(ctest_t *test) {
    CHECK(test, landfit_path_is_layout(core_str_from_cstr("lib/mod/foo/catalog/foo.lock")));
    CHECK(test, landfit_path_is_layout(core_str_from_cstr("systems/bar/catalog/bar.lock")));
    CHECK(test, landfit_path_is_layout(core_str_from_cstr("apps/demo/demo.lock")));
    CHECK(test, !landfit_path_is_layout(core_str_from_cstr("lib/mod/foo/tests/fixture.lock")));
    CHECK(test, !landfit_path_is_layout(core_str_from_cstr("tools/example/example.lock")));
    CHECK(test, !landfit_path_is_layout(core_str_from_cstr("lib/mod/foo/src/foo.c")));
    static const char diff[] = "README.md\0lib/mod/foo/catalog/foo.lock\0";
    CHECK(test, landfit_diff_has_layout((core_str_t){diff, sizeof diff - 1u}));
}

static void finds_nearest_buck_folder(ctest_t *test) {
    memset(&g_buck, 0, sizeof g_buck);
    CHECK(test, landfit_folder_add(&g_buck, core_str_from_cstr(".")));
    CHECK(test, landfit_folder_add(&g_buck, core_str_from_cstr("lib/base/core")));
    CHECK(test, landfit_folder_add(&g_buck, core_str_from_cstr("tools/landfit")));
    CHECK(test, core_str_eq(landfit_nearest_buck(core_str_from_cstr("lib/base/core/src/str.c"), &g_buck),
                            core_str_from_cstr("lib/base/core")));
    CHECK(test, core_str_eq(landfit_nearest_buck(core_str_from_cstr("docs/notes.md"), &g_buck),
                            core_str_from_cstr(".")));
}

static landorder_step g_step;

static void collapses_over_32_folders(ctest_t *test) {
    memset(&g_dirs, 0, sizeof g_dirs);
    char path[32];
    for (uint32_t index = 0u; index < 40u; index++) {
        (void)snprintf(path, sizeof path, "lib/group/pkg%02u", index);
        CHECK(test, landfit_folder_add(&g_dirs, core_str_from_cstr(path)));
    }
    memset(&g_step, 0, sizeof g_step);
    size_t used = 0u;
    landfit_collapse_folders(&g_dirs, &g_step, g_folder_store, &used);
    CHECK_EQ_U64(test, g_step.folders, 1u);
    CHECK(test, core_str_eq(g_step.folder[0].folder, core_str_from_cstr("lib/group")));
}

static void cuts_conflicts_at_512(ctest_t *test) {
    size_t used = 0u;
    for (uint32_t index = 0u; index < 513u; index++) {
        int written = snprintf(g_many_paths + used, sizeof g_many_paths - used, "gen/file_%04u.c", index);
        CHECK(test, written > 0);
        used += (size_t)written + 1u;
    }
    uint32_t found = 0u;
    uint32_t kept = 0u;
    bool cut = landfit_collect_conflicts((core_str_t){g_many_paths, used}, &g_room, &found, &kept);
    CHECK(test, cut);
    CHECK_EQ_U64(test, found, 513u);
    CHECK_EQ_U64(test, kept, LANDORDER_PATHS);
}

static void overlong_conflict_path_marks_cut(ctest_t *test) {
    static const char first[] = "gen/out.c";
    size_t used = sizeof first;
    memcpy(g_many_paths, first, used);
    memcpy(g_many_paths + used, "src/", 4u);
    used += 4u;
    memset(g_many_paths + used, 'a', LANDORDER_PATH_BYTES);
    used += LANDORDER_PATH_BYTES;
    g_many_paths[used] = '\0';
    used += 1u;
    uint32_t found = 0u;
    uint32_t kept = 0u;
    bool cut = landfit_collect_conflicts((core_str_t){g_many_paths, used}, &g_room, &found, &kept);
    CHECK(test, cut);
    CHECK_EQ_U64(test, found, 2u);
    CHECK_EQ_U64(test, kept, 1u);
}

static void a_conflict_path_that_cannot_be_written_is_counted_and_left_out(ctest_t *test) {
    static const char paths[] = "a\tb\0a\x7f" "b\0c d";
    uint32_t found = 0u;
    uint32_t kept = 0u;
    CHECK(test, landfit_collect_conflicts((core_str_t){paths, sizeof paths}, &g_room, &found, &kept));
    CHECK_EQ_U64(test, found, 3u);
    CHECK_EQ_U64(test, kept, 1u);
    CHECK(test, core_str_eq(g_room.conflict_paths[0], core_str_from_cstr("c d")));
}

static void collapse_two(core_str_t first, const char *second) {
    size_t used = 0u;
    memset(&g_dirs, 0, sizeof g_dirs);
    memset(&g_step, 0, sizeof g_step);
    (void)landfit_folder_add(&g_dirs, first);
    (void)landfit_folder_add(&g_dirs, core_str_from_cstr(second));
    landfit_collapse_folders(&g_dirs, &g_step, g_folder_store, &used);
}

static bool step_folder_is(uint32_t index, const char *name) {
    return index < g_step.folders && core_str_eq(g_step.folder[index].folder, core_str_from_cstr(name));
}

static void a_folder_that_cannot_be_written_becomes_the_nearest_above(ctest_t *test) {
    collapse_two(core_str_from_cstr("a/tab\tdir/deep"), "b");
    CHECK_EQ_U64(test, g_step.folders, 2u);
    CHECK(test, step_folder_is(0u, "a"));
    CHECK(test, step_folder_is(1u, "b"));
    collapse_two(core_str_from_cstr("a/del\x7f"), "a");
    CHECK_EQ_U64(test, g_step.folders, 1u);
    CHECK(test, step_folder_is(0u, "a"));
    collapse_two(core_str_from_cstr("tab\tdir"), "b");
    CHECK_EQ_U64(test, g_step.folders, 2u);
    CHECK(test, step_folder_is(0u, "."));
}

static void a_folder_name_at_the_limit_stays_and_one_byte_more_does_not(ctest_t *test) {
    char name[LANDORDER_NAME_BYTES + 1];
    memset(name, 'n', sizeof name);
    memcpy(name, "a/", 2u);
    collapse_two((core_str_t){name, LANDORDER_NAME_BYTES}, "b");
    CHECK_EQ_U64(test, g_step.folder[0].folder.len, LANDORDER_NAME_BYTES);
    collapse_two((core_str_t){name, LANDORDER_NAME_BYTES + 1u}, "b");
    CHECK(test, step_folder_is(0u, "a"));
}

static void checks_relative_safe_paths(ctest_t *test) {
    CHECK(test, landfit_relative_safe(core_str_from_cstr("gen/out.c")));
    CHECK(test, !landfit_relative_safe(core_str_from_cstr("")));
    CHECK(test, !landfit_relative_safe(core_str_from_cstr("/etc/passwd")));
    CHECK(test, !landfit_relative_safe(core_str_from_cstr("gen/../secret")));
    CHECK(test, !landfit_relative_safe(core_str_from_cstr("gen/./out.c")));
    CHECK(test, !landfit_relative_safe(core_str_from_cstr("gen\\out.c")));
}

static void copy_repo_path_rejects_over_1000(ctest_t *test) {
    memset(g_repo_in, 'a', sizeof g_repo_in - 1u);
    g_repo_in[sizeof g_repo_in - 1u] = '\0';
    CHECK(test, !landfit_copy_repo_path((core_str_t){g_repo_in, 0u}, g_repo_out));
    CHECK(test, landfit_copy_repo_path((core_str_t){g_repo_in, GITRUN_PATH_BYTES}, g_repo_out));
    CHECK_EQ_U64(test, strlen(g_repo_out), GITRUN_PATH_BYTES);
    CHECK(test, !landfit_copy_repo_path((core_str_t){g_repo_in, GITRUN_PATH_BYTES + 1u}, g_repo_out));
}

static landfit_path_kind fake_made_probe(const char *path) {
    if (strcmp(path, "root/gen") == 0) return LANDFIT_PATH_UNSAFE;
    if (strcmp(path, "root/target") == 0) return LANDFIT_PATH_DIR;
    if (strcmp(path, "root/target/ok.c") == 0) return LANDFIT_PATH_REGULAR;
    return LANDFIT_PATH_MISSING;
}

static void made_file_parent_symlink_missing_is_error(ctest_t *test) {
    CHECK_EQ_U64(test, landfit_check_made_with("root", core_str_from_cstr("gen/out.c"), fake_made_probe),
                 LANDFIT_GIT_ERROR);
    CHECK_EQ_U64(test, landfit_check_made_with("root", core_str_from_cstr("absent/out.c"), fake_made_probe),
                 LANDFIT_GIT_MISSING);
    CHECK_EQ_U64(test, landfit_check_made_with("root", core_str_from_cstr("target/ok.c"), fake_made_probe),
                 LANDFIT_GIT_OK);
}

CTEST_SUITE("landfit_parse",
            {"parses_commit_and_author", parses_commit_and_author},
            {"rejects_bad_commit", rejects_bad_commit},
            {"parses_guard_answers", parses_guard_answers},
            {"detects_layout_locks", detects_layout_locks},
            {"finds_nearest_buck_folder", finds_nearest_buck_folder},
            {"collapses_over_32_folders", collapses_over_32_folders},
            {"cuts_conflicts_at_512", cuts_conflicts_at_512},
            {"overlong_conflict_path_marks_cut", overlong_conflict_path_marks_cut},
            {"a_conflict_path_that_cannot_be_written_is_counted_and_left_out",
             a_conflict_path_that_cannot_be_written_is_counted_and_left_out},
            {"a_folder_that_cannot_be_written_becomes_the_nearest_above",
             a_folder_that_cannot_be_written_becomes_the_nearest_above},
            {"a_folder_name_at_the_limit_stays_and_one_byte_more_does_not",
             a_folder_name_at_the_limit_stays_and_one_byte_more_does_not},
            {"checks_relative_safe_paths", checks_relative_safe_paths},
            {"copy_repo_path_rejects_over_1000", copy_repo_path_rejects_over_1000},
            {"made_file_parent_symlink_missing_is_error", made_file_parent_symlink_missing_is_error})
