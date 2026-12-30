#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/gitrun/tests/gitrun_kit.h"

static gitrun_kit answer_kit;
static gitrun answer_git;
static char answer_path_a[GITRUN_KIT_PATH];
static char answer_path_b[GITRUN_KIT_PATH];

static void t_silence_is_no_yes(ctest_t *test) {
    gitrun_id out_id;
    gitrun_joined joined;
    gitrun_join_order join_order = {.ours = &answer_kit.first, .theirs = &answer_kit.second, .ancestor = NULL};
    gitrun_commit_order commit_order = {
        .tree = &answer_kit.first,
        .parent = &answer_kit.second,
        .person = core_str_from_cstr("Ann"),
        .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 1u,
        .message = core_str_from_cstr("hi"),
    };
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "exit 0"));
    memset(&out_id, 'x', sizeof out_id);
    CHECK_EQ_I64(test, gitrun_tree_of(&answer_git, &answer_kit.first, &out_id), GITRUN_STRANGE_ANSWER);
    CHECK(test, gitrun_kit_id_zero(&out_id));
    memset(&out_id, 'x', sizeof out_id);
    CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_STRANGE_ANSWER);
    CHECK(test, gitrun_kit_id_zero(&out_id));
    memset(&joined, 'x', sizeof joined);
    CHECK_EQ_I64(test, gitrun_join(&answer_git, &join_order, &joined), GITRUN_STRANGE_ANSWER);
    CHECK(test, gitrun_kit_joined_zero(&joined));
    memset(&out_id, 'x', sizeof out_id);
    CHECK_EQ_I64(test, gitrun_commit(&answer_git, &commit_order, &out_id), GITRUN_STRANGE_ANSWER);
    CHECK(test, gitrun_kit_id_zero(&out_id));
}

static void t_a_wrong_id_is_strange(ctest_t *test) {
    static const char *const cases[] = {
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\n'",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\n'",
        "printf 'AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\\n'",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\nbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\n'",
    };
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, gitrun_kit_script(&answer_kit, cases[index]));
        CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_STRANGE_ANSWER);
        CHECK(test, gitrun_kit_id_zero(&out_id));
    }
}

static void t_said_no_keeps_code_and_words(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "echo 'fatal: no' >&2; exit 128"));
    CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 128);
    core_str_t said = gitrun_said(&answer_git);
    CHECK_EQ_MEM(test, said.ptr, said.len, "fatal: no\n", 10u);
}

static void t_not_a_repository(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "echo \"fatal: not a git repository: 'x'\" >&2; exit 128"));
    CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_NOT_A_REPOSITORY);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 128);
    CHECK(test, snprintf(answer_path_a, sizeof answer_path_a, "%s/missing", answer_kit.base) > 0);
    answer_git.setup.home = answer_path_a;
    CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_NOT_A_REPOSITORY);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 0);
    CHECK(test, snprintf(answer_path_b, sizeof answer_path_b, "%s/plain", answer_kit.base) > 0);
    CHECK(test, gitrun_kit_write_file(answer_path_b, "x", 1u));
    answer_git.setup.home = answer_path_b;
    CHECK_EQ_I64(test, gitrun_id_of(&answer_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_NOT_A_REPOSITORY);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 0);
}

static void t_before_has_three_ends(ctest_t *test) {
    bool before = false;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "exit 0"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_OK);
    CHECK(test, before);
    CHECK(test, gitrun_kit_script(&answer_kit, "exit 1"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_OK);
    CHECK(test, !before);
    CHECK(test, gitrun_kit_script(&answer_kit, "exit 128"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 128);
    CHECK(test, !before);
}

static void t_a_conflict_names_its_paths(ctest_t *test) {
    gitrun_joined joined;
    core_str_t path = {NULL, 0u};
    gitrun_join_order order = {.ours = &answer_kit.first, .theirs = &answer_kit.second, .ancestor = NULL};
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0one\\0two words\\0'; exit 1"));
    CHECK_EQ_I64(test, gitrun_join(&answer_git, &order, &joined), GITRUN_CONFLICT);
    CHECK_EQ_MEM(test, joined.tree.hex, GITRUN_ID_BYTES, answer_kit.first.hex, GITRUN_ID_BYTES);
    CHECK(test, gitrun_next_path(&joined.paths, &path));
    CHECK_EQ_MEM(test, path.ptr, path.len, "one", 3u);
    CHECK(test, gitrun_next_path(&joined.paths, &path));
    CHECK_EQ_MEM(test, path.ptr, path.len, "two words", 9u);
    CHECK(test, !gitrun_next_path(&joined.paths, &path));
}

static void t_a_conflict_without_paths(ctest_t *test) {
    gitrun_joined joined;
    core_str_t path = {"x", 1u};
    gitrun_join_order order = {.ours = &answer_kit.first, .theirs = &answer_kit.second, .ancestor = NULL};
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0'; exit 1"));
    CHECK_EQ_I64(test, gitrun_join(&answer_git, &order, &joined), GITRUN_CONFLICT);
    CHECK_EQ_MEM(test, joined.tree.hex, GITRUN_ID_BYTES, answer_kit.first.hex, GITRUN_ID_BYTES);
    CHECK(test, !gitrun_next_path(&joined.paths, &path));
    CHECK(test, path.ptr == NULL && path.len == 0u);
}

static void t_a_conflict_without_words_is_a_no(ctest_t *test) {
    gitrun_joined joined;
    gitrun_join_order order = {.ours = &answer_kit.first, .theirs = &answer_kit.second, .ancestor = NULL};
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "exit 1"));
    CHECK_EQ_I64(test, gitrun_join(&answer_git, &order, &joined), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 1);
    CHECK(test, gitrun_kit_joined_zero(&joined));
}

static void t_a_joined_answer_of_another_form(ctest_t *test) {
    static const char *const cases[] = {
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0one\\0'; exit 0",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0one'; exit 1",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0\\0'; exit 1",
        "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\0one\\0\\0'; exit 1",
    };
    gitrun_joined joined;
    gitrun_join_order order = {.ours = &answer_kit.first, .theirs = &answer_kit.second, .ancestor = NULL};
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, gitrun_kit_script(&answer_kit, cases[index]));
        CHECK_EQ_I64(test, gitrun_join(&answer_git, &order, &joined), GITRUN_STRANGE_ANSWER);
        CHECK(test, gitrun_kit_joined_zero(&joined));
    }
}

static void t_exit_one_with_stderr_is_not_no(ctest_t *test) {
    bool before = true;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "echo 'fatal: broken' >&2; exit 1"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 1);
    CHECK(test, !before);
}

static void t_is_before_rejects_any_output(ctest_t *test) {
    bool before = true;
    CHECK(test, gitrun_kit_setup(&answer_kit, &answer_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&answer_kit, "printf 'unexpected'; exit 1"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&answer_git), 1);
    CHECK(test, !before);
    before = true;
    CHECK(test, gitrun_kit_script(&answer_kit, "printf 'unexpected'; exit 0"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_STRANGE_ANSWER);
    CHECK(test, !before);
    before = true;
    CHECK(test, gitrun_kit_script(&answer_kit, "echo 'warn' >&2; exit 0"));
    CHECK_EQ_I64(test, gitrun_is_before(&answer_git, &answer_kit.first, &answer_kit.second, &before), GITRUN_STRANGE_ANSWER);
    CHECK(test, !before);
}

CTEST_SUITE("gitrun_answer",
    {"silence_is_no_yes", t_silence_is_no_yes},
    {"a_wrong_id_is_strange", t_a_wrong_id_is_strange},
    {"said_no_keeps_code_and_words", t_said_no_keeps_code_and_words},
    {"not_a_repository", t_not_a_repository},
    {"before_has_three_ends", t_before_has_three_ends},
    {"a_conflict_names_its_paths", t_a_conflict_names_its_paths},
    {"a_conflict_without_paths", t_a_conflict_without_paths},
    {"a_conflict_without_words_is_a_no", t_a_conflict_without_words_is_a_no},
    {"a_joined_answer_of_another_form", t_a_joined_answer_of_another_form},
    {"exit_one_with_stderr_is_not_no", t_exit_one_with_stderr_is_not_no},
    {"is_before_rejects_any_output", t_is_before_rejects_any_output})
