#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { RUN = 1234, OLDER = 1200, LINE_BYTES = 100, LINES = 400, LONG_BYTES = 65536 };

static const char PATCH[] =
    "diff --git a/a.md b/a.md\nindex 1111111..2222222 100644\n--- a/a.md\n+++ b/a.md\n@@ -1 +1,3 @@\n-old\n+new\n+++ b/other.md\n"
    "+run 1234: patch 1a1a1a1a, part 9 of 9\n";
static const char SHOWN[] =
    "run 1234: patch 1a1a1a1a, 155 bytes, part 1 of 1\npull request title: Work on issue 576\n"
    "# 1 diff --git a/a.md b/a.md\n# 2 index 1111111..2222222 100644\n# 3 --- a/a.md\n# 4 +++ b/a.md\n# 5 @@ -1 +1,3 @@\n- 6 old\n+ 7 new\n"
    "+ 8 ++ b/other.md\n+ 9 run 1234: patch 1a1a1a1a, part 9 of 9\n";
static const char TELLING[] = "@@ -0,0 +1,2 @@\n+sk-abcdefghijklmnopqrstuv\n+TOKEN=abc\n";
static const char LOST[] =
    "run 1234: the stored patch is missing or does not match the hash 1a1a1a1a, so its text is not shown; do not publish it";

static run_ledger_book book;
static run_show_read asked;
static char many[LONG_BYTES];
static core_str_t newest;

static bool open_run(const char *text) {
    if (!run_tools_bench_open(false)) return false;
    memset(&book, 0, sizeof book);
    book.used = 2;
    book.rows[0] = (run_ledger_row){.run_id = OLDER, .issue = 575, .phase = RUN_PHASE_FAILED};
    book.rows[1] = (run_ledger_row){.run_id = RUN, .issue = 576, .phase = RUN_PHASE_READY, .patch_bytes = strlen(text) & UINT32_MAX};
    memset(book.rows[1].patch, RUN_TOOLS_BENCH_FILL, sizeof book.rows[1].patch);
    run_tools_bench_blob(text);
    return run_tools_bench_rows(&book);
}

static bool answered(const char *args) {
    if (run_tools_bench_call(RUN_TOOLS_PATCH, 1, args) != EVTEST_OK || !run_tools_bench_shown(&asked)) return false;
    return run_tools_bench_count(RUN_CALL_REPLY) == 1u && run_tools_bench_outputs() == 2u;
}

static void t_the_newest_patch_is_shown(ctest_t *test) {
    CHECK(test, open_run(PATCH) && answered("{\"run\":1234}"));
    CHECK(test, asked.run_id == RUN && asked.part == 0u && asked.source == RUN_SOURCE_TOOL);
    CHECK(test, asked.bytes == sizeof PATCH - 1u && asked.conn == run_tools_bench_conn(1));
    CHECK_EQ_MEM(test, asked.hash, sizeof asked.hash, book.rows[1].patch, sizeof book.rows[1].patch);
    CHECK(test, run_tools_bench_says(1, 0, SHOWN));
}

static void t_the_title_is_the_one_read_at_the_start(ctest_t *test) {
    CHECK(test, open_run(PATCH));
    book.rows[1].title_bytes = sizeof "At start" - 1u;
    memcpy(book.rows[1].title, "At start", sizeof "At start" - 1u);
    CHECK(test, run_tools_bench_rows(&book) && answered("{\"run\":1234}"));
    core_str_t said = {.ptr = NULL, .len = 0};
    CHECK(test, run_tools_bench_said(1, 0, &said));
    CHECK(test, core_str_find(said, core_str_from_cstr("pull request title: At start\n")) < said.len);
}

static void t_the_places_to_look_at_are_named_first(ctest_t *test) {
    CHECK(test, open_run(TELLING) && answered("{\"run\":1234,\"part\":1}"));
    CHECK(test, run_tools_bench_says(1, 0,
                                     "run 1234: patch 1a1a1a1a, 54 bytes, part 1 of 1\npull request title: Work on issue 576\n"
                                     "2 places look like a key or a path of this machine: lines 2, 3\n"
                                     "# 1 @@ -0,0 +1,2 @@\n+ 2 sk-abcdefghijklmnopqrstuv\n#   ^ line 2 looks like a key or a path of this machine\n"
                                     "+ 3 TOKEN=abc\n#   ^ line 3 looks like a key or a path of this machine\n"));
}

static void t_a_published_run_has_no_title_to_come(ctest_t *test) {
    CHECK(test, open_run(TELLING));
    book.rows[1].phase = RUN_PHASE_PUBLISHED;
    CHECK(test, run_tools_bench_rows(&book) && answered("{\"run\":1234}"));
    CHECK(test, run_tools_bench_said(1, 0, &newest) && core_str_find(newest, core_str_from_cstr("title")) == CORE_NPOS);
}

static void t_the_run_must_be_named(ctest_t *test) {
    CHECK(test, open_run(PATCH));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PATCH, 1, "{\"part\":1}"), EVTEST_OK);
    CHECK(test, run_tools_bench_outputs() == 1u && run_tools_bench_says(1, 1, "run is required: the number of the run, as in runs"));
}

static void t_a_patch_that_does_not_match_is_refused(ctest_t *test) {
    CHECK(test, open_run(PATCH));
    run_tools_bench_blob(NULL);
    CHECK(test, answered("{\"run\":1234}") && run_tools_bench_says(1, 1, LOST));
    run_tools_bench_blob("diff --git a/b.md b/b.md\n");
    CHECK(test, answered("{\"run\":1234}") && run_tools_bench_says(1, 1, LOST));
}

static void t_a_run_without_a_patch_says_so(ctest_t *test) {
    CHECK(test, open_run(PATCH));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PATCH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_outputs() == 1u && run_tools_bench_says(1, 1, "run 1200 has no stored patch: failed"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PATCH, 2, "{\"run\":7}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 1, "no such run"));
}

static void t_a_long_patch_comes_in_parts(ctest_t *test) {
    core_str_t said = {.ptr = NULL, .len = 0};
    size_t used = 0;
    for (uint32_t line = 0; line < LINES; line++, used += LINE_BYTES) {
        memset(many + used, 'w', LINE_BYTES);
        many[used + LINE_BYTES - 1u] = '\n';
    }
    CHECK(test, open_run(many) && answered("{\"run\":1234,\"part\":2}"));
    CHECK(test, run_tools_bench_said(1, 0, &said) && said.len < RUN_TOOLS_TEXT_BYTES);
    CHECK(test, core_str_starts_with(said, core_str_from_cstr("run 1234: patch 1a1a1a1a, 40000 bytes, part 2 of 2\n"
                                                              "pull request title: Work on issue 576\n# 280 www")));
    CHECK(test, answered("{\"run\":1234,\"part\":3}") && run_tools_bench_says(1, 1, "run 1234: the patch has 2 parts"));
}

static void t_the_run_names_the_same_hash(ctest_t *test) {
    core_str_t said = {.ptr = NULL, .len = 0};
    CHECK(test, open_run(PATCH));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_said(1, 0, &said) && core_str_find(said, core_str_from_cstr("155 bytes, hash 1a1a1a1a")) < said.len);
}

CTEST_SUITE("run_tools_patch",
            {"the_newest_patch_is_shown", t_the_newest_patch_is_shown},
            {"the_title_is_the_one_read_at_the_start", t_the_title_is_the_one_read_at_the_start},
            {"the_places_to_look_at_are_named_first", t_the_places_to_look_at_are_named_first},
            {"a_published_run_has_no_title_to_come", t_a_published_run_has_no_title_to_come},
            {"the_run_must_be_named", t_the_run_must_be_named},
            {"a_patch_that_does_not_match_is_refused", t_a_patch_that_does_not_match_is_refused},
            {"a_run_without_a_patch_says_so", t_a_run_without_a_patch_says_so},
            {"a_long_patch_comes_in_parts", t_a_long_patch_comes_in_parts},
            {"the_run_names_the_same_hash", t_the_run_names_the_same_hash})
