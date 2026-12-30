#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "tools/guard/tests/guard_kit.h"

extern int symlink(const char *target, const char *path);

static char g_large[GUARD_FILE_BYTES + 2];

static guard_state read_broken(void *context, core_str_t path, guard_file *file) {
    const char *broken = context;
    file->bytes[0] = '\n';
    file->size = 1;
    return core_str_eq(path, core_str_from_cstr(broken)) ? GUARD_NOT_READ : GUARD_PLAIN;
}

static bool link_to(guard_kit_side side, const char *path, const char *target) {
    return symlink(target, guard_kit_place(side, path)) == 0;
}

static guard_result look_with(char *old_broken, char *new_broken) {
    const guard_change change = {.before = {old_broken, read_broken}, .after = {new_broken, read_broken}, .paths = {"one\ntwo\n", 8}};
    return guard_look(guard_kit_work(), &change);
}

static void t_a_file_that_cannot_be_read_gives_no_answer(ctest_t *test) {
    static char none[] = "none";
    static char two[] = "two";
    static char list[] = "tools/guard/files.tsv";
    CHECK_EQ_I64(test, look_with(none, none).exit, GUARD_NOBODY);
    CHECK_EQ_I64(test, look_with(two, none).exit, GUARD_NO_ANSWER);
    CHECK_EQ_I64(test, look_with(none, two).exit, GUARD_NO_ANSWER);
    CHECK_EQ_I64(test, look_with(none, two).fault, GUARD_FILE_NOT_READ);
    CHECK_EQ_I64(test, look_with(list, none).exit, GUARD_NO_ANSWER);
    CHECK_EQ_I64(test, look_with(list, none).fault, GUARD_LIST_NOT_READ);
}

static void t_a_protected_file_that_is_gone_asks_the_owner(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "open.tsv", "a\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "tools/box/one", "a\n"));
    CHECK_EQ_I64(test, guard_kit_run("open.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("the owner\topen.tsv\tlooser: the file is gone\n"));
    CHECK_EQ_I64(test, guard_kit_run("tools/box/one\n"), GUARD_OWNER);
}

static void t_a_new_file_is_compared_with_nothing(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, "shut.tsv", "a\n"));
    CHECK_EQ_I64(test, guard_kit_run("shut.tsv\n"), GUARD_TWO_READERS);
}

static void t_a_link_is_never_followed(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "shut.tsv", "a\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, "other.tsv", "a\n"));
    CHECK(test, link_to(GUARD_KIT_NEW, "shut.tsv", "other.tsv"));
    CHECK_EQ_I64(test, guard_kit_run("shut.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("the owner\tshut.tsv\tnot known: a link"));
}

static void t_a_folder_that_became_a_link_has_lost_its_files(ctest_t *test) {
    CHECK(test, guard_kit_begin("lists/shut.tsv\tlines_shut\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "lists/shut.tsv", "a\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, "other/shut.tsv", "a\n"));
    CHECK(test, link_to(GUARD_KIT_NEW, "lists", "other"));
    CHECK_EQ_I64(test, guard_kit_run("lists/shut.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("looser: the file is gone"));
}

static void t_a_folder_and_a_pipe_are_no_files(ctest_t *test) {
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "shut.tsv", "a\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, "shut.tsv/one", "a\n"));
    CHECK_EQ_I64(test, guard_kit_run("shut.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("not known: a link, a folder"));
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "open.tsv", "a\n"));
    CHECK(test, mkfifo(guard_kit_place(GUARD_KIT_NEW, "open.tsv"), 0600) == 0);
    CHECK_EQ_I64(test, guard_kit_run("open.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("not known: a link, a folder"));
}

static void t_a_file_over_1_mib_is_not_known(ctest_t *test) {
    memset(g_large, 'a', sizeof g_large - 1);
    g_large[GUARD_FILE_BYTES - 1] = '\n';
    g_large[GUARD_FILE_BYTES] = '\0';
    CHECK(test, guard_kit_begin(guard_kit_list));
    CHECK(test, guard_kit_both("shut.tsv", g_large, g_large));
    CHECK_EQ_I64(test, guard_kit_run("shut.tsv\n"), GUARD_TWO_READERS);
    g_large[GUARD_FILE_BYTES] = '\n';
    CHECK(test, guard_kit_both("shut.tsv", "a\n", g_large));
    CHECK(test, guard_kit_both("free.tsv", "a\n", g_large));
    CHECK_EQ_I64(test, guard_kit_run("shut.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_out("not known: larger than 1 MiB"));
    CHECK_EQ_I64(test, guard_kit_run("free.tsv\n"), GUARD_NOBODY);
}

static void t_a_watched_file_that_nobody_can_read_asks_the_owner(ctest_t *test) {
    memset(g_large, 'a', sizeof g_large - 1);
    g_large[GUARD_FILE_BYTES] = '\n';
    CHECK(test, guard_kit_begin("day.tsv\twatched\nlink.tsv\twatched\nfolder.tsv\twatched\n"));
    CHECK(test, guard_kit_both("day.tsv", "a\n", "b\n"));
    CHECK_EQ_I64(test, guard_kit_run("day.tsv\n"), GUARD_TWO_READERS);
    CHECK(test, guard_kit_both("day.tsv", "a\n", g_large));
    CHECK_EQ_I64(test, guard_kit_run("day.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_both("day.tsv", g_large, "a\n"));
    CHECK_EQ_I64(test, guard_kit_run("day.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "link.tsv", "a\n"));
    CHECK(test, link_to(GUARD_KIT_NEW, "link.tsv", "day.tsv"));
    CHECK_EQ_I64(test, guard_kit_run("link.tsv\n"), GUARD_OWNER);
    CHECK(test, guard_kit_put(GUARD_KIT_OLD, "folder.tsv", "a\n"));
    CHECK(test, guard_kit_put(GUARD_KIT_NEW, "folder.tsv/one", "a\n"));
    CHECK_EQ_I64(test, guard_kit_run("folder.tsv\n"), GUARD_OWNER);
}

CTEST_SUITE("guard_folder",
            {"a_file_that_cannot_be_read_gives_no_answer", t_a_file_that_cannot_be_read_gives_no_answer},
            {"a_protected_file_that_is_gone_asks_the_owner", t_a_protected_file_that_is_gone_asks_the_owner},
            {"a_new_file_is_compared_with_nothing", t_a_new_file_is_compared_with_nothing},
            {"a_link_is_never_followed", t_a_link_is_never_followed},
            {"a_folder_that_became_a_link_has_lost_its_files", t_a_folder_that_became_a_link_has_lost_its_files},
            {"a_folder_and_a_pipe_are_no_files", t_a_folder_and_a_pipe_are_no_files},
            {"a_file_over_1_mib_is_not_known", t_a_file_over_1_mib_is_not_known},
            {"a_watched_file_that_nobody_can_read_asks_the_owner", t_a_watched_file_that_nobody_can_read_asks_the_owner})
