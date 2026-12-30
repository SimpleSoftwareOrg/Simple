#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { RUN = 1000, NEXT = 1001, OLD_RUNS = 5, MANY = 70, NAME_ENDS = 130, PATCH_MOST = 64, LONG_NAME = 80, LONGER_NAME = 231 };

static const char TWO[] = "owner tools/ci/run.sh\nowner tools/checks/one.py\nreaders tools/scopes.toml\n";
static const char TITLED[] = "[\"patch_name\",\"patch_facts\",\"patch_guard\",\"patch_words\",\"patch_buttons\"]";
static const char PLAIN[] = "[\"patch_name\",\"patch_facts\",\"patch_words\",\"patch_buttons\"]";

static run_screen_guard *guarded(uint16_t owner, uint16_t readers, const char *rows) {
    run_screen_guard *guard = &look_kit_view.guards[0];
    (void)look_kit_open(RUN_PHASE_READY);
    (void)look_kit_patch(0, 1);
    guard->files = (owner + readers) & UINT16_MAX;
    guard->owner_files = owner;
    guard->bytes = strlen(rows) & UINT16_MAX;
    memcpy(guard->text, rows, guard->bytes);
    return guard;
}

static void t_the_files_and_who_must_agree_stand_above_publish(ctest_t *test) {
    (void)guarded(0, 1, "readers tools/scopes.toml\n");
    CHECK(test, look_kit_emits() && look_kit_has(TITLED));
    CHECK(test, look_kit_has("\"guard\":\"Protected files. Two readers must agree on 1, and the owner when one gets looser: tools/scopes.toml. \""));
    (void)guarded(2, 1, TWO);
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("The owner must agree on 2: tools/ci/run.sh, and 1 more. "
                             "Two readers must agree on 1, and the owner when one gets looser: tools/s"));
}

static void t_the_owner_is_said_when_no_name_fits(ctest_t *test) {
    (void)guarded(1, 2, "");
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("Protected files. The owner must agree on 1. Two readers must agree on 2, and the owner when one gets looser. \""));
}

static void t_files_that_were_not_compared_are_said(ctest_t *test) {
    guarded(0, 0, "")->unread_files = 4;
    CHECK(test, look_kit_emits() && look_kit_has(TITLED));
    CHECK(test, look_kit_has("\"guard\":\"Names too long, look yourself at 4 more files. \""));
}

static void t_a_patch_without_one_shows_nothing(ctest_t *test) {
    (void)guarded(0, 0, "");
    CHECK(test, look_kit_emits() && look_kit_has(PLAIN) && look_kit_has("\"guard\":\"\""));
}

static void t_an_answer_that_is_not_kept_is_said(ctest_t *test) {
    guarded(0, 0, "")->run_id = NEXT;
    CHECK(test, look_kit_emits() && look_kit_has(TITLED));
    CHECK(test, look_kit_has("\"guard\":\"It is not known here whether this patch changes a protected file"));
    look_kit_view.patch.what = RUN_SHOW_SAID;
    CHECK(test, look_kit_emits() && look_kit_has("\"guard\":\"\""));
}

static void t_the_longest_words_fit(ctest_t *test) {
    char rows[RUN_SCREEN_GUARD_MAX];
    run_screen_guard *guard = guarded(0, 0, "");
    memset(rows, 'W', sizeof rows);
    memcpy(rows, "owner ", strlen("owner "));
    memcpy(rows + NAME_ENDS, "\nreaders ", strlen("\nreaders "));
    rows[sizeof rows - 1u] = '\n';
    memcpy(guard->text, rows, sizeof rows);
    guard->bytes = sizeof rows;
    guard->files = PATCH_MOST;
    guard->owner_files = PATCH_MOST - 2;
    guard->unread_files = PATCH_MOST;
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("WWW, and 1 more. \",\"publish\""));
}

static bool kept(uint64_t run_id, uint32_t files, const char *text) {
    const run_screen_guard *guard = run_screen_guard_of(screen_bench_view(), run_id);
    if (guard == NULL || guard->files != files || guard->owner_files != files || guard->unread_files != 1u || guard->bytes != strlen(text)) return false;
    return memcmp(guard->text, text, guard->bytes) == 0;
}

static void t_the_answers_of_the_newest_runs_are_kept(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_guarded(RUN, 3, TWO), EVTEST_OK);
    CHECK(test, kept(RUN, 3, TWO));
    CHECK_EQ_I64(test, screen_bench_guarded(RUN, 0, ""), EVTEST_OK);
    CHECK(test, kept(RUN, 0, ""));
    for (uint32_t index = 0; index < OLD_RUNS; index++) {
        CHECK_EQ_I64(test, screen_bench_guarded((uint64_t)NEXT + index, 1, "owner a\n"), EVTEST_OK);
    }
    CHECK(test, !kept(RUN, 0, ""));
    for (uint32_t index = OLD_RUNS - RUN_SCREEN_GUARDS; index < OLD_RUNS; index++) {
        CHECK(test, kept((uint64_t)NEXT + index, 1, "owner a\n"));
    }
}

static void t_only_whole_rows_are_kept(ctest_t *test) {
    static const char odd_row[] = "owner ab\n";
    static char rows[MANY * sizeof odd_row];
    size_t used = 0;
    for (uint32_t index = 0; index < MANY; index++) {
        memcpy(rows + used, odd_row, sizeof odd_row);
        used += sizeof odd_row - 1u;
    }
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_guarded(RUN, MANY, rows), EVTEST_OK);
    CHECK_EQ_U64(test, run_screen_guard_of(screen_bench_view(), RUN)->bytes % (sizeof odd_row - 1u), 0);
    CHECK(test, run_screen_guard_of(screen_bench_view(), RUN)->bytes > 0);
    CHECK(test, RUN_SCREEN_GUARD_MAX % (sizeof odd_row - 1u) != 0u);
}

static void three_long(char *rows, const char *mark) {
    for (uint32_t index = 0; index < 3; index++) {
        rows = (char *)memcpy(rows, mark, strlen(mark)) + strlen(mark);
        rows = (char *)memset(rows, 'W', LONG_NAME) + LONG_NAME;
        *rows++ = '\n';
    }
    *rows = 0;
}

static void t_the_rest_of_many_long_names_is_counted(ctest_t *test) {
    char rows[RUN_SCREEN_GUARD_MAX + 1];
    three_long(rows, "readers ");
    guarded(0, PATCH_MOST, rows)->unread_files = PATCH_MOST;
    CHECK(test, look_kit_emits() && look_kit_has("WWW, and 61 more. \",\"publish\""));
    three_long(rows, "owner ");
    guarded(PATCH_MOST, 0, rows)->unread_files = PATCH_MOST;
    CHECK(test, look_kit_emits() && look_kit_has("WWW, and 61 more. \",\"publish\""));
}

static void look_at_kept(void) {
    (void)look_kit_open(RUN_PHASE_READY);
    (void)look_kit_patch(0, 1);
    memcpy(look_kit_view.guards, screen_bench_view()->guards, sizeof look_kit_view.guards);
}

static void t_the_end_of_a_long_name_is_shown(ctest_t *test) {
    char row[RUN_SCREEN_GUARD_MAX + 1] = "owner tools/ci/";
    size_t used = strlen(row);
    memset(row + used, 'x', LONGER_NAME);
    memcpy(row + used + LONGER_NAME, "\n", sizeof "\n");
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_guarded(RUN, 1, row), EVTEST_OK);
    look_at_kept();
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("he owner must agree on 1: ...xxx") && look_kit_has("look yourself at 1 more"));
}

static void t_a_run_whose_answer_was_pushed_out_says_so(ctest_t *test) {
    CHECK(test, screen_bench_open());
    for (uint32_t index = 0; index < OLD_RUNS; index++) {
        CHECK_EQ_I64(test, screen_bench_guarded((uint64_t)RUN + index, 1, "owner a\n"), EVTEST_OK);
    }
    look_at_kept();
    CHECK(test, look_kit_emits() && look_kit_has("It is not known here whether"));
}

CTEST_SUITE("run_guard_look",
            {"the_files_and_who_must_agree_stand_above_publish", t_the_files_and_who_must_agree_stand_above_publish},
            {"the_owner_is_said_when_no_name_fits", t_the_owner_is_said_when_no_name_fits},
            {"files_that_were_not_compared_are_said", t_files_that_were_not_compared_are_said},
            {"a_patch_without_one_shows_nothing", t_a_patch_without_one_shows_nothing},
            {"an_answer_that_is_not_kept_is_said", t_an_answer_that_is_not_kept_is_said},
            {"the_longest_words_fit", t_the_longest_words_fit},
            {"the_answers_of_the_newest_runs_are_kept", t_the_answers_of_the_newest_runs_are_kept},
            {"only_whole_rows_are_kept", t_only_whole_rows_are_kept},
            {"the_rest_of_many_long_names_is_counted", t_the_rest_of_many_long_names_is_counted},
            {"the_end_of_a_long_name_is_shown", t_the_end_of_a_long_name_is_shown},
            {"a_run_whose_answer_was_pushed_out_says_so", t_a_run_whose_answer_was_pushed_out_says_so})
