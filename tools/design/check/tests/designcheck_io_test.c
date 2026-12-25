#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

extern int symlink(const char *target, const char *linkpath);

static designcheck_input_file many_files[DESIGNCHECK_FILES + 1];
static char many_names[DESIGNCHECK_FILES + 1][32];
static char file_path[384];
static char target_path[384];
static char big_text[DESIGNCHECK_FILE_BYTES + 1];

static void check_empty_and_too_many(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(NULL, 0u), 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.error_count, 1u);
    for (uint32_t index = 0; index <= DESIGNCHECK_FILES; index++) {
        (void)snprintf(many_names[index], sizeof many_names[index], "f%02u.design", index);
        many_files[index] = (designcheck_input_file){core_str_from_cstr(many_names[index]), designcheck_kit_root_design()};
    }
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_files, DESIGNCHECK_FILES + 1u), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "too_many_files") == 0);
}

static void check_bad_forms(ctest_t *test) {
    designcheck_input_file broken[] = {
        {core_str_from_cstr("bad.design"), core_str_from_cstr("form 1\nkind design\nunknown line\n")},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(broken, 1u), 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, 3u);
    CHECK(test, designcheck_write_error(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("bad.design:3: unknown_word: the first word of the line is not known in this kind of form\n"));

    static const char card_text[] =
        "form 1\nkind card\nname door.note\ngoal A note.\nrule R1 One rule.\nexample X1 for R1\n"
        "when door.scan ticket=1\nthen door.refused ticket=1\nwhere systems/door\ndone make\nnot none\nneeds none\n";
    designcheck_input_file wrong_kind[] = {
        {core_str_from_cstr("card.design"), core_str_from_cstr(card_text)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(wrong_kind, 1u), 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "bad_kind") == 0);
}

static void check_symlink_disk(ctest_t *test) {
    (void)snprintf(target_path, sizeof target_path, "%s/target.txt", designcheck_kit_dir());
    (void)snprintf(file_path, sizeof file_path, "%s/link.design", designcheck_kit_dir());
    designcheck_kit_write("target.txt", designcheck_kit_root_design());
    CHECK_EQ_U64(test, (uint64_t)symlink(target_path, file_path), 0u);
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "unreadable_file") == 0);
    designcheck_kit_drop("link.design");
    designcheck_kit_drop("target.txt");
}

static void check_oversized_disk(ctest_t *test) {
    core_str_t root = designcheck_kit_root_design();
    memcpy(big_text, root.ptr, root.len);
    memset(big_text + root.len, 'a', sizeof big_text - root.len);
    designcheck_kit_write("big.design", (core_str_t){big_text, sizeof big_text});
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "unreadable_file") == 0);
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, 0u);
    designcheck_kit_drop("big.design");
}

static void check_too_many_disk(ctest_t *test) {
    for (uint32_t index = 0; index <= DESIGNCHECK_FILES; index++) {
        (void)snprintf(many_names[index], sizeof many_names[index], "f%02u.design", index);
        designcheck_kit_write(many_names[index], designcheck_kit_root_design());
    }
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "too_many_files") == 0);
    for (uint32_t index = 0; index <= DESIGNCHECK_FILES; index++) designcheck_kit_drop(many_names[index]);
}

static int run_padded(size_t folder_bytes) {
    static char padded[DESIGNCHECK_PATH_BYTES + 1];
    size_t used = strlen(designcheck_kit_dir());
    memcpy(padded, designcheck_kit_dir(), used);
    memset(padded + used, '/', folder_bytes - used);
    padded[folder_bytes] = '\0';
    designcheck_reset(&designcheck_kit_state);
    return designcheck_run_folder(padded, NULL, &designcheck_kit_state);
}

static void check_long_paths(ctest_t *test) {
    static char long_name[DESIGNCHECK_NAME_LEN + 1];
    static const char short_name[] = "lamp.design";
    size_t most = DESIGNCHECK_PATH_BYTES - sizeof short_name;
    designcheck_kit_write(short_name, core_str_from_cstr("form 1\nkind design\nname lamp\ngoal Light.\none person yes\n"
                                                         "in lamp.on from button\nmodule systems/lamp\nrisk low ok\n"));
    CHECK_EQ_U64(test, (uint64_t)run_padded(most), 0u);
    CHECK_EQ_U64(test, (uint64_t)run_padded(most + 1u), 2u);
    CHECK_EQ_STR(test, designcheck_kit_state.error.rule, "bad_path");
    designcheck_kit_drop(short_name);
    memset(long_name, 'a', DESIGNCHECK_NAME_LEN);
    memcpy(long_name + DESIGNCHECK_NAME_LEN - 7, ".design", 7u);
    designcheck_kit_write(long_name, designcheck_kit_root_design());
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK_EQ_STR(test, designcheck_kit_state.error.rule, "bad_path");
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, 0u);
    designcheck_kit_drop(long_name);
}

static void check_folder_errors(ctest_t *test) {
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder("no_such_design_dir_1369", NULL, &designcheck_kit_state), 2u);
    CHECK(test, designcheck_kit_make_dir());
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "empty_folder") == 0);
    designcheck_kit_write("bad.design", core_str_from_cstr("form 1\nkind design\nbad\n"));
    designcheck_reset(&designcheck_kit_state);
    CHECK_EQ_U64(test, (uint64_t)designcheck_run_folder(designcheck_kit_dir(), NULL, &designcheck_kit_state), 2u);
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, 3u);
    designcheck_kit_drop("bad.design");
    check_symlink_disk(test);
    check_oversized_disk(test);
    check_too_many_disk(test);
    check_long_paths(test);
    designcheck_kit_drop_dir();
}

static void t_a_file_that_cannot_be_read_is_exit_2_and_never_0(ctest_t *test) {
    check_empty_and_too_many(test);
    check_bad_forms(test);
    check_folder_errors(test);
}

CTEST_SUITE("designcheck_io",
            {"a_file_that_cannot_be_read_is_exit_2_and_never_0", t_a_file_that_cannot_be_read_is_exit_2_and_never_0})
