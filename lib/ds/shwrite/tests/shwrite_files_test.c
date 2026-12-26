#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"

static void t_mv_moves_files_and_folders(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("mv|a.txt|b", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("a.txt")->kind, SHWRITE_GONE);
    CHECK_EQ_U64(test, shwrite_kit_find("b")->kind, SHWRITE_FILE);
    state = shwrite_kit_ask("mv|a.txt|run.sh|lib", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("lib/run.sh")->mode, TREEROWS_EXECUTABLE);
    CHECK_EQ_U64(test, shwrite_kit_find("lib/a.txt")->mode, TREEROWS_PLAIN);
    state = shwrite_kit_ask("mv|lib|new", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 4);
    CHECK_EQ_U64(test, shwrite_kit_find("new/one.c")->kind, SHWRITE_FILE);
    CHECK_EQ_U64(test, shwrite_kit_find("new/deep/two.c")->kind, SHWRITE_FILE);
    CHECK_EQ_U64(test, shwrite_kit_find("lib/one.c")->kind, SHWRITE_GONE);
    CHECK_EQ_U64(test, shwrite_kit_find("lib/deep/two.c")->kind, SHWRITE_GONE);
    state = shwrite_kit_ask("mv|a.txt|lib/", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("lib/a.txt")->kind, SHWRITE_FILE);
}

typedef struct mode_case {
    const char *words;
    const char *target;
    treerows_mode mode;
    const char *bytes;
} mode_case;

static void check_mode_transfer(ctest_t *test, const mode_case *row) {
    const shwrite_kit_state *state = shwrite_kit_ask(row->words, "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find(row->target)->mode, row->mode);
    CHECK(test, core_str_eq(shwrite_kit_find(row->target)->content, core_str_from_cstr(row->bytes)));
}

static void t_the_mode_of_a_target_that_is_there(ctest_t *test) {
    static const mode_case rows[] = {
        {"cp|run.sh|a.txt", "a.txt", TREEROWS_PLAIN, "go\n"},
        {"cp|a.txt|run.sh", "run.sh", TREEROWS_EXECUTABLE, "one\ntwo\nthree\n"},
        {"cp|run.sh|n", "n", TREEROWS_EXECUTABLE, "go\n"},
        {"mv|run.sh|a.txt", "a.txt", TREEROWS_EXECUTABLE, "go\n"},
        {"mv|a.txt|run.sh", "run.sh", TREEROWS_PLAIN, "one\ntwo\nthree\n"},
    };
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_mode_transfer(test, &rows[index]);
}

static void t_cp_copies_and_leaves_the_old(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("cp|a.txt|b", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 1);
    CHECK(test, shwrite_kit_find("a.txt") == NULL);
    state = shwrite_kit_ask("cp|-r|lib|new", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 2);
    CHECK(test, shwrite_kit_folder("there"));
    state = shwrite_kit_ask("cp|-r|lib|there", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("there/lib/one.c")->kind, SHWRITE_FILE);
}

static void t_rm_takes_a_folder_only_with_r(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("rm|lib", "");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text, "rm: lib: is a folder, use -r\n");
    state = shwrite_kit_ask("rm|-rf|lib|nope", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 2);
    state = shwrite_kit_ask("rm|a.txt|nope", "");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->list->count, 0);
    state = shwrite_kit_ask("rm|way", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, shwrite_kit_find("way")->kind, SHWRITE_GONE);
}

static void t_a_move_into_itself_is_refused(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_ask("mv|lib|lib/deep", "")->answer == SHWRITE_REFUSED);
    CHECK(test, shwrite_kit_ask("mv|a.txt|a.txt", "")->answer == SHWRITE_REFUSED);
    CHECK(test, shwrite_kit_ask("cp|-r|lib|lib/x", "")->answer == SHWRITE_REFUSED);
    CHECK(test, shwrite_kit_ask("mv|a.txt|no/", "")->answer == SHWRITE_REFUSED);
    CHECK(test, shwrite_kit_set("into/lib/keep", TREEROWS_PLAIN, "k\n"));
    CHECK_EQ_STR(test, shwrite_kit_ask("mv|lib|into", "")->said.text, "mv: into/lib: is a folder with files\n");
    CHECK(test, shwrite_kit_ask("mv|a.txt|run.sh|no", "")->answer == SHWRITE_REFUSED);
}

static void t_a_full_path_is_shortened(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("mv|/tree/a.txt|./b", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 2);
    CHECK(test, shwrite_kit_find("a.txt") != NULL && shwrite_kit_find("b") != NULL);
    state = shwrite_kit_ask("rm|-r|/tree/./lib/", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK(test, shwrite_kit_find("lib/one.c") != NULL);
    CHECK_EQ_U64(test, shwrite_kit_ask("tee|/treexn", "x\n")->answer, SHWRITE_NOT_OURS);
}

static void check_chmod_and_tee(ctest_t *test) {
    const shwrite_kit_state *state = shwrite_kit_ask("chmod|+x|lib", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 0);
    state = shwrite_kit_ask("chmod|+x|a.txt|nope", "");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text, "chmod: nope: no such file\n");
    CHECK_EQ_U64(test, state->list->count, 0);
    state = shwrite_kit_ask("tee|x|y", "data\n");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 2);
    CHECK(test, state->list->passes_on);
}

static void t_small_words(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("mkdir|-p|x/y|lib", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 1);
    CHECK_EQ_U64(test, shwrite_kit_find("x/y")->kind, SHWRITE_FOLDER);
    state = shwrite_kit_ask("touch|n|a.txt", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 1);
    state = shwrite_kit_ask("chmod|+x|a.txt|run.sh", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK_EQ_U64(test, state->list->count, 1);
    CHECK_EQ_U64(test, shwrite_kit_find("a.txt")->mode, TREEROWS_EXECUTABLE);
    check_chmod_and_tee(test);
}

static void t_unknown_forms_are_not_ours(ctest_t *test) {
    static const char *const cases[] = {
        "rm|-i|a.txt", "rm|.", "rm|../x", "rm|-r|other", "mv|-n|a.txt|b", "mv|a.txt",
        "cp|-a|lib|x", "cp|way|x", "mkdir|x", "chmod|644|a.txt", "chmod|+x|way",
        "mkdir|-p|way", "touch|-d|x|y", "touch|way/x", "rm|way/one.c", "mv|a.txt|way", "dd",
    };
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const shwrite_kit_state *state = shwrite_kit_ask(cases[index], "");
        CHECK(test, state->sound && state->answer == SHWRITE_NOT_OURS);
        CHECK_EQ_U64(test, state->said.length, 0);
    }
}

CTEST_SUITE("shwrite_files",
            {"mv_moves_files_and_folders", t_mv_moves_files_and_folders},
            {"the_mode_of_a_target_that_is_there", t_the_mode_of_a_target_that_is_there},
            {"cp_copies_and_leaves_the_old", t_cp_copies_and_leaves_the_old},
            {"rm_takes_a_folder_only_with_r", t_rm_takes_a_folder_only_with_r},
            {"a_move_into_itself_is_refused", t_a_move_into_itself_is_refused},
            {"a_full_path_is_shortened", t_a_full_path_is_shortened},
            {"small_words", t_small_words},
            {"unknown_forms_are_not_ours", t_unknown_forms_are_not_ours})
