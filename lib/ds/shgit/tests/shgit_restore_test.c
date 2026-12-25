#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shgit/tests/shgit_kit.h"

enum { WHOLE = 1 << 20 };

static shgit_kit_said g_said;

static void check_change(ctest_t *test, size_t index, const shgit_change *want) {
    shgit_change change;
    CHECK(test, shgit_kit_change(index, &change));
    CHECK_EQ_U64(test, change.mode, want->mode);
    CHECK(test, core_str_eq(change.path, want->path));
    CHECK(test, core_str_eq(change.content, want->content));
}

static void expect_row(ctest_t *test, size_t index, const char *path, const char *text) {
    shgit_change want = {TREEROWS_PLAIN, core_str_from_cstr(path), core_str_from_cstr(text)};
    check_change(test, index, &want);
}

static void t_restore_gives_one_edit(ctest_t *test) {
    static const char *const cases[] = {"git|restore|a.txt", "git|checkout|--|a.txt", "git|checkout|HEAD|--|./a.txt"};
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        shgit_kit_run(cases[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
        CHECK_EQ_U64(test, g_said.exit_code, 0);
        CHECK_EQ_STR(test, g_said.output, "");
        CHECK_EQ_STR(test, g_said.errors, "");
        CHECK_EQ_U64(test, g_said.change_count, 1u);
        expect_row(test, 0, "a.txt", "one\ntwo\nthree\n");
    }
}

static void t_a_folder_and_a_mode(ctest_t *test) {
    shgit_change link = {TREEROWS_LINK, core_str_from_cstr("way"), core_str_from_cstr("lib")};
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|restore|gone|run.sh|way", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_U64(test, g_said.change_count, 4u);
    expect_row(test, 0, "gone/deep/one.c", "int one;\n");
    expect_row(test, 1, "gone/two.c", "int two;\nint more;\n");
    expect_row(test, 2, "run.sh", "echo run\n");
    check_change(test, 3, &link);
    shgit_kit_run("git|restore|lib", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_U64(test, g_said.change_count, 2u);
    expect_row(test, 0, "lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c", "int long_one;\n");
    expect_row(test, 1, "lib/one.c", "int one;\nint two;\n");
}

static void t_what_is_the_same_gives_nothing(ctest_t *test) {
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|restore|same", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.output, "");
    CHECK_EQ_STR(test, g_said.errors, "");
}

static void t_one_bad_path_changes_nothing(ctest_t *test) {
    CHECK(test, shgit_kit_open());
    shgit_kit_run("git|restore|a.txt|nope", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.errors, "git restore: nope: no such file in the version\n");
    shgit_kit_run("git|restore|a.txt|lib/new.c", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.errors, "git restore: lib/new.c: is new, the version does not have it. To delete it: rm lib/new.c\n");
    shgit_kit_run("git|checkout|--|a.txt|nope", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.errors, "git checkout: nope: no such file in the version\n");
}

static void t_something_is_in_the_way(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "d/a", TREEROWS_PLAIN, core_str_from_cstr("x\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "f", TREEROWS_PLAIN, core_str_from_cstr("y\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "d", TREEROWS_PLAIN, core_str_from_cstr("z\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "f/x", TREEROWS_PLAIN, core_str_from_cstr("w\n")));
    shgit_kit_run("git|restore|d", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.errors, "git restore: d/a: d is a file now. First: rm d\n");
    shgit_kit_run("git|restore|f", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK_EQ_STR(test, g_said.errors, "git restore: f: is a folder now. First: rm -r f\n");
}

static void t_another_repository_is_not_ours(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "r", TREEROWS_PLAIN, core_str_from_cstr("one")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "r", TREEROWS_REPOSITORY, core_str_from_cstr("two")));
    shgit_kit_run("git|restore|r", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    CHECK_EQ_U64(test, g_said.change_count, 0);
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "r", TREEROWS_REPOSITORY, core_str_from_cstr("one")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "r", TREEROWS_PLAIN, core_str_from_cstr("two")));
    shgit_kit_run("git|restore|r", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    CHECK_EQ_U64(test, g_said.change_count, 0);
}

static void t_other_forms_are_not_ours(ctest_t *test) {
    static const char *const cases[] = {
        "git|restore|--staged|a.txt",    "git|restore|a.txt|--staged", "git|restore|a.txt|--source=HEAD",
        "git|restore|a.txt|--|b.txt",    "git|checkout|a.txt",         "git|checkout|--",
        "git|restore",                   "git|restore|a*",             "git|restore|/",
        "git|restore|/tree//",
    };
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        shgit_kit_run(cases[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
        CHECK_EQ_STR(test, g_said.errors, "");
        CHECK_EQ_U64(test, g_said.change_count, 0);
    }
    shgit_kit_run("git|restore|--|-a", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_STR(test, g_said.errors, "git restore: -a: no such file in the version\n");
}

CTEST_SUITE("shgit_restore", {"restore_gives_one_edit", t_restore_gives_one_edit}, {"a_folder_and_a_mode", t_a_folder_and_a_mode},
            {"what_is_the_same_gives_nothing", t_what_is_the_same_gives_nothing},
            {"one_bad_path_changes_nothing", t_one_bad_path_changes_nothing}, {"something_is_in_the_way", t_something_is_in_the_way},
            {"another_repository_is_not_ours", t_another_repository_is_not_ours},
            {"other_forms_are_not_ours", t_other_forms_are_not_ours})
