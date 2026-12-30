#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/clone_rows/sparse_words.h"
#include "ctest/ctest.h"

static const clone_rows_spec spec = {.git = "/usr/bin/git", .usage = "/usr/bin/du", .mirror = "/srv/factory/work/mirror",
                                     .hooks = "/srv/factory/work/hooks", .gate = "/srv/factory/work/gate-mirror",
                                     .blobs = "/srv/factory/blobs"};
static const char copy_text[] = "/usr/bin/git\0clone\0--quiet\0--no-checkout\0--no-hardlinks\0--template=\0"
                                "--config=core.hooksPath=/srv/factory/work/hooks\0--\0/srv/factory/work/mirror\0.";
static const char sparse_text[] = "/usr/bin/git\0sparse-checkout\0set\0--no-cone\0/*\0"
                                  "!AGENTS.md\0!AGENTS.override.md\0!CLAUDE.md\0!CLAUDE.local.md\0!GEMINI.md\0"
                                  "!.cursorrules\0!.mcp.json\0!opencode.json\0!opencode.jsonc\0!.claude\0!.agent\0"
                                  "!.agents\0!.opencode\0!.gemini\0!.cursor\0!.codex";
static const char switch_text[] = "/usr/bin/git\0switch\0--quiet\0--detach\0?";
static const char unremote_text[] = "/usr/bin/git\0remote\0remove\0origin";
static const char base_text[] = "/usr/bin/git\0rev-parse\0--verify\0HEAD";
static const char size_text[] = "/usr/bin/du\0-s\0--block-size=1\0.";
static const char gate_text[] = "/usr/bin/git\0-c\0protocol.file.allow=always\0-c\0"
                                "submodule.gate.url=/srv/factory/work/gate-mirror\0submodule\0update\0--quiet\0--init\0gate";
static const char apply_text[] = "/usr/bin/git\0--attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904\0apply\0"
                                 "--index\0--whitespace=nowarn\0/srv/factory/blobs/";
static const char diff_text[] = "/usr/bin/git\0--no-replace-objects\0"
                                "--attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904\0diff\0--cached\0"
                                "--no-ext-diff\0--no-textconv\0--binary\0--no-renames\0--no-color\0--full-index\0"
                                "--unified=3\0--inter-hunk-context=0\0--diff-algorithm=myers\0--indent-heuristic\0"
                                "--src-prefix=a/\0--dst-prefix=b/\0--ignore-submodules=none\0?\0--";
static clone_rows_list list;
static char joined[CLONE_ROWS_TEXT_BYTES + CLONE_ROWS_PIECES_MAX * 2];
static char wide_path[CLONE_ROWS_PATH_MAX + 1];

static size_t join_list(void) {
    size_t used = 0;
    for (uint32_t index = 0; index < list.count; index++) {
        const char *text = list.pieces[index].slot == CLONE_ROWS_REVISION ? "?" : list.pieces[index].text;
        size_t len = strlen(text) + 1u;
        memcpy(joined + used, text, len);
        used += len;
    }
    return used;
}

static bool built_as(uint8_t step, const char *want, size_t len, uint32_t count) {
    if (!clone_rows_build(&spec, step, &list) || list.count != count) return false;
    return join_list() == len && memcmp(joined, want, len) == 0;
}

static void t_the_copy_list_is_whole(ctest_t *test) {
    CHECK(test, built_as(CLONE_ROWS_COPY, copy_text, sizeof copy_text, 10u));
    CHECK_EQ_U64(test, list.pieces[6].slot, CLONE_ROWS_FIXED);
    CHECK_EQ_STR(test, list.pieces[6].text, "--config=core.hooksPath=/srv/factory/work/hooks");
    CHECK(test, list.pieces[0].text == list.text);
    CHECK_EQ_U64(test, list.used, sizeof copy_text);
}

static void t_each_step_has_its_words(ctest_t *test) {
    CHECK(test, built_as(CLONE_ROWS_SPARSE, sparse_text, sizeof sparse_text, 21u));
    CHECK(test, built_as(CLONE_ROWS_SWITCH, switch_text, sizeof switch_text, 5u));
    CHECK_EQ_U64(test, list.pieces[4].slot, CLONE_ROWS_REVISION);
    CHECK(test, list.pieces[4].text == NULL);
    CHECK(test, built_as(CLONE_ROWS_UNREMOTE, unremote_text, sizeof unremote_text, 4u));
    CHECK(test, built_as(CLONE_ROWS_BASE, base_text, sizeof base_text, 4u));
    CHECK(test, built_as(CLONE_ROWS_SIZE, size_text, sizeof size_text, 4u));
    CHECK(test, built_as(CLONE_ROWS_GATE, gate_text, sizeof gate_text, 10u));
}

static void t_the_follow_rows_have_their_words(ctest_t *test) {
    CHECK(test, built_as(CLONE_ROWS_APPLY, apply_text, sizeof apply_text, 6u));
    CHECK_EQ_U64(test, list.pieces[5].slot, CLONE_ROWS_HASH);
    CHECK_EQ_STR(test, list.pieces[5].text, "/srv/factory/blobs/");
    CHECK(test, built_as(CLONE_ROWS_DIFF, diff_text, sizeof diff_text, 20u));
    CHECK_EQ_U64(test, list.pieces[18].slot, CLONE_ROWS_REVISION);
    CHECK(test, list.pieces[18].text == NULL);
}

static void t_the_sparse_words_are_those_that_the_real_git_gets(ctest_t *test) {
    CHECK(test, clone_rows_build(&spec, CLONE_ROWS_SPARSE, &list));
    size_t program = strlen(list.pieces[0].text) + 1u;
    size_t len = join_list();
    for (size_t index = 0; index < len; index++) {
        if (joined[index] == '\0') joined[index] = '\n';
    }
    CHECK_EQ_MEM(test, joined + program, len - program, (const char *)clone_rows_sparse_words, clone_rows_sparse_words_len);
}

static void t_a_bad_spec_or_step_builds_nothing(ctest_t *test) {
    clone_rows_spec bad = spec;
    bad.mirror = "relative/mirror";
    CHECK(test, clone_rows_build(&spec, CLONE_ROWS_COPY, &list));
    CHECK(test, !clone_rows_build(&bad, CLONE_ROWS_COPY, &list));
    CHECK_EQ_U64(test, list.count, 0u);
    CHECK_EQ_U64(test, list.used, 0u);
    CHECK(test, !clone_rows_build(&spec, CLONE_ROWS_STEPS, &list));
    CHECK_EQ_U64(test, list.count, 0u);
    CHECK(test, !clone_rows_build(NULL, CLONE_ROWS_COPY, &list));
    CHECK(test, !clone_rows_build(&spec, CLONE_ROWS_COPY, NULL));
}

static void t_the_longest_paths_fit(ctest_t *test) {
    clone_rows_spec wide;
    memset(wide_path, 'a', CLONE_ROWS_PATH_MAX);
    wide_path[0] = '/';
    wide_path[CLONE_ROWS_PATH_MAX] = '\0';
    wide = (clone_rows_spec){.git = wide_path, .usage = wide_path, .mirror = wide_path, .hooks = wide_path,
                             .gate = wide_path, .blobs = wide_path};
    CHECK(test, clone_rows_build(&wide, CLONE_ROWS_COPY, &list));
    CHECK_EQ_U64(test, list.used, 855u);
    for (uint8_t step = 0; step < CLONE_ROWS_STEPS; step++) CHECK(test, clone_rows_build(&wide, step, &list));
}

static void t_a_repository_without_a_gate_asks_for_its_head(ctest_t *test) {
    clone_rows_spec plain = spec;
    size_t len;
    plain.gate = NULL;
    CHECK(test, clone_rows_build(&plain, CLONE_ROWS_GATE, &list));
    len = join_list();
    CHECK_EQ_MEM(test, joined, len, base_text, sizeof base_text);
}

CTEST_SUITE("clone_rows_build",
            {"a_repository_without_a_gate_asks_for_its_head", t_a_repository_without_a_gate_asks_for_its_head},
            {"the_copy_list_is_whole", t_the_copy_list_is_whole},
            {"each_step_has_its_words", t_each_step_has_its_words},
            {"the_follow_rows_have_their_words", t_the_follow_rows_have_their_words},
            {"the_sparse_words_are_those_that_the_real_git_gets", t_the_sparse_words_are_those_that_the_real_git_gets},
            {"a_bad_spec_or_step_builds_nothing", t_a_bad_spec_or_step_builds_nothing},
            {"the_longest_paths_fit", t_the_longest_paths_fit})
