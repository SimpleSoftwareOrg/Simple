#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shgit/tests/shgit_golden.h"
#include "lib/ds/shgit/tests/shgit_kit.h"

enum { WHOLE = 1 << 20, MANY_FILES = 4096, BIG_LINES = 65537 };

static shgit_kit_said g_said;
static treerows_row g_many_rows[MANY_FILES];
static char g_many_paths[MANY_FILES * 5];
static char g_big_text[BIG_LINES * 2];
static char g_broken_patch[SHGIT_KIT_ROOM];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static void compare_golden(ctest_t *test, size_t budget, size_t room) {
    CHECK(test, shgit_kit_open());
    CHECK(test, shgit_golden_row_count == 45u);
    for (size_t index = 0; index < shgit_golden_row_count; index++) {
        const shgit_golden_row *row = &shgit_golden_rows[index];
        shgit_kit_run(row->words, budget, room, &g_said);
        CHECK(test, !g_said.over);
        CHECK_EQ_STR(test, g_said.answer == SHGIT_DONE ? row->words : "not done", row->words);
        CHECK_EQ_U64(test, g_said.exit_code, 0);
        CHECK_EQ_U64(test, g_said.change_count, 0);
        CHECK_EQ_STR(test, strcmp(g_said.output, row->output) == 0 ? row->words : "wrong output", row->words);
        CHECK_EQ_STR(test, g_said.output, row->output);
        CHECK_EQ_STR(test, g_said.errors, "");
    }
}

static void t_each_command_says_what_git_says(ctest_t *test) {
    compare_golden(test, WHOLE, SHGIT_KIT_ROOM);
}

static void t_small_turns_say_the_same(ctest_t *test) {
    compare_golden(test, 1u, 1u);
}

static void t_words_that_change_nothing(ctest_t *test) {
    static const char *const cases[] = {
        "git|diff|HEAD",     "git|diff|--cached", "git|diff|--staged", "git|--no-pager|diff",
        "git|-P|diff",       "git|diff|.",        "git|diff|./",       "git|diff|/tree",
        "git|diff|/tree/",
    };
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        shgit_kit_run(cases[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
        CHECK_EQ_U64(test, g_said.exit_code, 0);
        CHECK_EQ_STR(test, g_said.output, shgit_golden_rows[0].output);
        CHECK_EQ_STR(test, g_said.errors, "");
    }
}

static bool drop_one_plus_line(core_str_t patch, char *out, size_t *out_len) {
    size_t pos = 0;
    while (pos < patch.len) {
        size_t end = pos;
        while (end < patch.len && patch.ptr[end] != '\n') end++;
        if (end < patch.len && patch.ptr[pos] == '+' && !(end - pos >= 3u && patch.ptr[pos + 1u] == '+')) {
            memcpy(out, patch.ptr, pos);
            memcpy(out + pos, patch.ptr + end + 1u, patch.len - end - 1u);
            *out_len = patch.len - (end + 1u - pos);
            return true;
        }
        pos = end < patch.len ? end + 1u : patch.len;
    }
    return false;
}

static void setup_patch_trees(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "a", TREEROWS_PLAIN, text_of("1\n2\n3\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "b/c", TREEROWS_PLAIN, text_of("x\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "e", TREEROWS_PLAIN, text_of("")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "l", TREEROWS_LINK, text_of("a")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "a", TREEROWS_EXECUTABLE, text_of("1\n3\n4")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "b/d", TREEROWS_PLAIN, text_of("x\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "l", TREEROWS_PLAIN, text_of("file\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "n", TREEROWS_PLAIN, text_of("")));
}

static void t_diff_shows_what_the_patch_would_be(ctest_t *test) {
    size_t broken_len = 0;
    setup_patch_trees(test);
    shgit_kit_run("git|diff", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.errors, "");
    CHECK(test, shgit_kit_apply((core_str_t){g_said.output, g_said.output_length}));
    CHECK(test, drop_one_plus_line((core_str_t){g_said.output, g_said.output_length}, g_broken_patch, &broken_len));
    CHECK(test, !shgit_kit_apply((core_str_t){g_broken_patch, broken_len}));
}

static void t_a_name_that_is_no_path(ctest_t *test) {
    static const char *const bad[] = {
        "git|diff|main", "git|diff|latest|HEAD", "git|diff|a*", "git|diff|../x", "git|diff|--word-diff", "git|-C|/other|diff",
    };
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        shgit_kit_run(bad[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    }
    shgit_kit_run("git|diff|--|main", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, "");
    shgit_kit_hide_latest(true);
    shgit_kit_run("git|diff|latest", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
}

static void t_the_same_size_is_not_the_same(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "a", TREEROWS_PLAIN, text_of("one\n")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "a", TREEROWS_PLAIN, text_of("two\n")));
    shgit_kit_run("git|diff", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, "diff --git a/a b/a\n--- a/a\n+++ b/a\n@@ -1 +1 @@\n-one\n+two\n");
}

static void t_stat_compares_a_link_with_a_file(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "p", TREEROWS_LINK, text_of("a")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "p", TREEROWS_PLAIN, text_of("x\na")));
    shgit_kit_run("git|diff|--stat", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, " p | 1 +\n 1 file changed, 1 insertion(+)\n");
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "p", TREEROWS_PLAIN, text_of("a")));
    shgit_kit_run("git|diff|--stat", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, " p | 0\n 1 file changed, 0 insertions(+), 0 deletions(-)\n");
}

static void t_a_file_too_large_is_named(ctest_t *test) {
    for (size_t index = 0; index < BIG_LINES; index++) {
        g_big_text[index * 2u] = 'x';
        g_big_text[index * 2u + 1u] = '\n';
    }
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "big", TREEROWS_PLAIN, (core_str_t){g_big_text, sizeof g_big_text}));
    shgit_kit_run("git|diff", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, "diff --git a/big b/big\nnew file mode 100644\nBinary files /dev/null and b/big differ\n");
    CHECK_EQ_STR(test, g_said.errors, "git diff: big: too large to show; at most 16 MiB and 65536 lines\n");
    shgit_kit_run("git|diff|--stat", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, " big | Bin 0 -> 131074 bytes\n 1 file changed, 0 insertions(+), 0 deletions(-)\n");
    CHECK_EQ_STR(test, g_said.errors, "");
}

static void fill_many_base(void) {
    static const char digits[] = "0123456789";
    for (size_t index = 0; index < MANY_FILES; index++) {
        char *dst = g_many_paths + index * 5u;
        dst[0] = 'f';
        dst[1] = digits[(index / 1000u) % 10u];
        dst[2] = digits[(index / 100u) % 10u];
        dst[3] = digits[(index / 10u) % 10u];
        dst[4] = digits[index % 10u];
        g_many_rows[index].path_at = (index * 5u) & UINT32_MAX;
        g_many_rows[index].path_length = 5u;
        g_many_rows[index].mode = TREEROWS_PLAIN;
        g_many_rows[index].zero[0] = UINT8_MAX;
        g_many_rows[index].zero[1] = UINT8_MAX;
    }
}

static void t_too_many_files(ctest_t *test) {
    treerows_base base = {g_many_rows, g_many_paths, MANY_FILES, MANY_FILES * 5u};
    fill_many_base();
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set_base(SHGIT_KIT_WORK, &base, text_of("")));
    shgit_kit_run("git|diff|--name-only", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "f4096", TREEROWS_PLAIN, text_of("")));
    shgit_kit_run("git|diff", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_STR(test, g_said.output, "");
    CHECK_EQ_STR(test, g_said.errors, "git diff: more than 4096 files differ; name a path\n");
}

static void t_another_repository(ctest_t *test) {
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_VERSION, "r", TREEROWS_REPOSITORY, text_of("one")));
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, "r", TREEROWS_REPOSITORY, text_of("two")));
    shgit_kit_run("git|diff", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    shgit_kit_run("git|diff|--stat", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    shgit_kit_run("git|diff|--name-only", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_STR(test, g_said.output, "r\n");
}

static void t_root_slash_is_not_a_path(ctest_t *test) {
    static const char *const bad[] = {
        "git|diff|/", "git|diff|/tree//", "git|diff|.//", "git|status|/", "git|status|/tree//",
    };
    CHECK(test, shgit_kit_open());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        shgit_kit_run(bad[index], WHOLE, SHGIT_KIT_ROOM, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    }
}

static void t_leading_continuation_stat(ctest_t *test) {
    static const char bad_name[] = "\200aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char want[] = " ...aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa | 1 +\n 1 file changed, 1 insertion(+)\n";
    CHECK(test, shgit_kit_clear());
    CHECK(test, shgit_kit_set(SHGIT_KIT_WORK, bad_name, TREEROWS_PLAIN, text_of("a\n")));
    shgit_kit_run("git|diff|--stat", WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.errors, "");
    CHECK_EQ_STR(test, g_said.output, want);
}

static void t_place_option_edges(ctest_t *test) {
    static const core_str_t root_words[] = {{"git", 3}, {"-C", 2}, {"/", 1}, {"diff", 4}};
    static const core_str_t tree_words[] = {{"git", 3}, {"-C", 2}, {"/tree", 5}, {"diff", 4}};
    static const core_str_t tree_slash_words[] = {{"git", 3}, {"-C", 2}, {"/tree/", 6}, {"diff", 4}};
    shgit_call call = {
        .words = root_words, .count = 4, .place = {"", 0}, .title = {"t", 1},
        .work = shgit_kit_port(SHGIT_KIT_WORK), .version = shgit_kit_port(SHGIT_KIT_VERSION),
        .latest = shgit_kit_port(SHGIT_KIT_LATEST), .memory = shgit_kit_memory(),
    };
    CHECK(test, shgit_kit_open());
    shgit_kit_call(&call, WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_NOT_OURS);
    call.words = tree_words;
    call.place = (core_str_t){"/tree/", 6};
    shgit_kit_call(&call, WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
    call.words = tree_slash_words;
    shgit_kit_call(&call, WHOLE, SHGIT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHGIT_DONE);
}

CTEST_SUITE("shgit_diff", {"each_command_says_what_git_says", t_each_command_says_what_git_says},
            {"small_turns_say_the_same", t_small_turns_say_the_same}, {"words_that_change_nothing", t_words_that_change_nothing},
            {"diff_shows_what_the_patch_would_be", t_diff_shows_what_the_patch_would_be},
            {"a_name_that_is_no_path", t_a_name_that_is_no_path}, {"the_same_size_is_not_the_same", t_the_same_size_is_not_the_same},
            {"stat_compares_a_link_with_a_file", t_stat_compares_a_link_with_a_file},
            {"a_file_too_large_is_named", t_a_file_too_large_is_named}, {"too_many_files", t_too_many_files},
            {"another_repository", t_another_repository}, {"root_slash_is_not_a_path", t_root_slash_is_not_a_path},
            {"place_option_edges", t_place_option_edges}, {"leading_continuation_stat", t_leading_continuation_stat})
