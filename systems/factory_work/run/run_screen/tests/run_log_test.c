#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { OLDER = 1000, NEWEST = 2000, THIRD = 3000 };

static bool runs(uint64_t run_id) {
    return screen_bench_run(run_id) == EVTEST_OK && screen_bench_begin(run_id) == EVTEST_OK && screen_bench_started(run_id) == EVTEST_OK;
}

static bool prints(uint64_t run_id, uint32_t index, const char *text) {
    return screen_bench_output(run_id, PROC_STREAM_STDERR, index, text) == EVTEST_OK;
}

static bool ticks(void) {
    return screen_bench_tick() == EVTEST_OK;
}

static bool shows(uint64_t run_id, uint8_t what) {
    return screen_bench_show(run_id, 0, what) == EVTEST_OK;
}

static bool holds(const char *text) {
    const run_view *view = screen_bench_view();
    return view->text_bytes == strlen(text) && memcmp(view->text, text, view->text_bytes) == 0;
}

static bool opens(uint64_t run_id, const char *text) {
    return shows(run_id, RUN_SHOW_LOG) && holds(text);
}

static bool comes(const char *text) {
    return ticks() && holds(text);
}

static bool asks_for(uint64_t run_id, uint32_t lines) {
    run_output_wanted ask = {.run_id = run_id, .count = lines, .stream = PROC_STREAM_STDERR};
    return screen_bench_has(RUN_OUTPUT_WANTED, &ask, sizeof ask);
}

static void two_print_in_turns(ctest_t *test) {
    CHECK(test, screen_bench_open() && runs(OLDER) && runs(NEWEST));
    CHECK(test, prints(OLDER, 0, "a1\n") && prints(NEWEST, 0, "b1\n") && prints(OLDER, 1, "a2\n") && prints(NEWEST, 1, "b2\n"));
    CHECK(test, comes("b1\nb2\n"));
}

static void t_a_switch_asks_for_the_lines_of_the_other_run(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, opens(OLDER, "a1\na2\n") && asks_for(OLDER, 2u));
    CHECK(test, opens(0, "b1\nb2\n") && asks_for(NEWEST, 2u));
    CHECK_EQ_U64(test, screen_bench_view()->patch.open, 0u);
}

static void t_two_runs_print_in_turns_and_never_mix(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, opens(OLDER, "a1\na2\n") && ticks());
    CHECK(test, prints(NEWEST, 2, "b3\n") && screen_bench_wakes() == 0u);
    CHECK(test, prints(OLDER, 2, "a3\n") && screen_bench_wakes() == 1u);
    CHECK(test, comes("a1\na2\na3\n"));
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static bool prints_many(uint64_t run_id, uint32_t pieces) {
    bool printed = runs(run_id);
    for (uint32_t index = 0; index < pieces; index++) printed = printed && prints(run_id, index, "x\n");
    return printed;
}

static bool holds_lines(uint32_t lines) {
    const run_view *view = screen_bench_view();
    return view->log_first == 0u && view->log_count == lines && view->next == lines && view->text_bytes == lines * 2u;
}

static void t_a_long_log_comes_twelve_pieces_a_second(ctest_t *test) {
    CHECK(test, screen_bench_open() && prints_many(OLDER, 2u * RUN_SCREEN_ASKS + 2u) && runs(NEWEST));
    CHECK(test, shows(OLDER, RUN_SHOW_LOG) && holds_lines(12u));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), RUN_SCREEN_ASKS);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WINDOW), RUN_SCREEN_ASKS);
    CHECK(test, ticks() && holds_lines(2u * RUN_SCREEN_ASKS + 2u));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), 1u);
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), 0u);
}

static void t_a_tick_asks_as_often(ctest_t *test) {
    CHECK(test, screen_bench_open() && prints_many(NEWEST, 2u * RUN_SCREEN_ASKS + 1u));
    CHECK(test, ticks() && holds_lines(2u * RUN_SCREEN_ASKS));
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_OUTPUT_WANTED), RUN_SCREEN_ASKS);
    CHECK(test, ticks() && holds_lines(2u * RUN_SCREEN_ASKS + 1u));
}

static void t_a_piece_that_is_gone_is_passed_over(ctest_t *test) {
    CHECK(test, screen_bench_open() && runs(NEWEST) && prints(NEWEST, 0, "b1\n") && prints(NEWEST, 1, "b2\n") && prints(NEWEST, 2, "gone\n"));
    screen_bench_tamper(NULL);
    CHECK(test, comes("b1\nb2\n") && screen_bench_view()->next == 3u);
    CHECK(test, prints(NEWEST, 3, "b4\n") && comes("b4\n"));
    CHECK_EQ_U64(test, screen_bench_view()->log_first, 3u);
}

static void t_a_line_between_switch_and_tick_goes_to_its_own_run(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, opens(OLDER, "a1\na2\n") && prints(OLDER, 2, "a3\n") && prints(NEWEST, 2, "b3\n"));
    CHECK(test, opens(0, "b1\nb2\nb3\n") && prints(OLDER, 3, "a4\n") && comes("b1\nb2\nb3\n"));
    CHECK(test, opens(OLDER, "a1\na2\na3\na4\n"));
}

static void t_another_page_gives_the_card_its_log_back(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, opens(OLDER, "a1\na2\n") && ticks());
    CHECK(test, screen_bench_ended(OLDER) == EVTEST_OK && screen_bench_patch(OLDER, "diff --git a/a b/a\n") == EVTEST_OK);
    CHECK(test, shows(OLDER, RUN_SHOW_PATCH) && screen_bench_view()->patch.what == RUN_SHOW_PATCH && holds("") && screen_bench_wakes_after(1u));
    CHECK(test, comes("b1\nb2\n"));
}

static void take_row_of_the_page(run_ledger_row *row) {
    const run_screen_patch *patch = &screen_bench_view()->patch;
    row->run_id = patch->run_id;
    row->patch_bytes = patch->bytes;
    memcpy(row->patch, patch->hash, sizeof row->patch);
}

static void t_the_log_page_is_no_look_at_the_patch(ctest_t *test) {
    static run_ledger_row row;
    two_print_in_turns(test);
    CHECK(test, screen_bench_ended(OLDER) == EVTEST_OK && screen_bench_patch(OLDER, "diff --git a/a b/a\n") == EVTEST_OK);
    CHECK(test, shows(OLDER, RUN_SHOW_PATCH));
    take_row_of_the_page(&row);
    CHECK(test, row.run_id == OLDER && run_screen_opened(screen_bench_view(), &row));
    CHECK(test, shows(OLDER, RUN_SHOW_LOG) && !run_screen_shows(screen_bench_view(), &row));
    CHECK(test, !run_screen_opened(screen_bench_view(), &row));
}

static void t_the_disk_page_gives_it_back_too(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, opens(OLDER, "a1\na2\n") && shows(0, RUN_SHOW_DISK) && holds("b1\nb2\n"));
}

static void t_a_new_run_closes_the_page(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, shows(OLDER, RUN_SHOW_LOG) && runs(THIRD));
    CHECK_EQ_U64(test, screen_bench_view()->patch.open, 0u);
    CHECK_EQ_U64(test, run_screen_followed(screen_bench_view()), THIRD);
    CHECK(test, holds("") && prints(OLDER, 2, "a3\n") && comes(""));
    CHECK(test, prints(THIRD, 0, "c1\n") && comes("c1\n"));
}

static void t_the_last_lines_come_after_the_end(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, shows(OLDER, RUN_SHOW_LOG));
    CHECK(test, prints(OLDER, 2, "last\n") && screen_bench_ended(OLDER) == EVTEST_OK);
    CHECK(test, comes("a1\na2\nlast\n"));
    CHECK(test, run_screen_reads_log(screen_bench_view()));
}

static void t_a_restart_keeps_the_open_page(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, shows(OLDER, RUN_SHOW_LOG) && screen_bench_restart() == EVTEST_OK);
    CHECK_EQ_U64(test, run_screen_followed(screen_bench_view()), OLDER);
    CHECK(test, prints(OLDER, 2, "a3\n") && comes("a1\na2\na3\n"));
}

static void t_the_card_s_own_run_keeps_its_lines(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, shows(NEWEST, RUN_SHOW_LOG) && holds("b1\nb2\n") && screen_bench_kinds(RUN_OUTPUT_WANTED) == 0u);
    CHECK(test, opens(0, "b1\nb2\n") && screen_bench_kinds(RUN_OUTPUT_WANTED) == 0u);
}

static void t_an_unknown_run_has_no_lines(ctest_t *test) {
    two_print_in_turns(test);
    CHECK(test, shows(THIRD, RUN_SHOW_LOG) && holds("") && screen_bench_kinds(RUN_OUTPUT_WANTED) == 0u);
    CHECK(test, comes(""));
    CHECK(test, opens(0, "b1\nb2\n"));
}

CTEST_SUITE("run_log",
            {"the_log_page_is_no_look_at_the_patch", t_the_log_page_is_no_look_at_the_patch},
            {"a_switch_asks_for_the_lines_of_the_other_run", t_a_switch_asks_for_the_lines_of_the_other_run},
            {"a_long_log_comes_twelve_pieces_a_second", t_a_long_log_comes_twelve_pieces_a_second},
            {"a_tick_asks_as_often", t_a_tick_asks_as_often},
            {"a_piece_that_is_gone_is_passed_over", t_a_piece_that_is_gone_is_passed_over},
            {"the_disk_page_gives_it_back_too", t_the_disk_page_gives_it_back_too},
            {"two_runs_print_in_turns_and_never_mix", t_two_runs_print_in_turns_and_never_mix},
            {"a_line_between_switch_and_tick_goes_to_its_own_run", t_a_line_between_switch_and_tick_goes_to_its_own_run},
            {"another_page_gives_the_card_its_log_back", t_another_page_gives_the_card_its_log_back},
            {"a_new_run_closes_the_page", t_a_new_run_closes_the_page},
            {"the_last_lines_come_after_the_end", t_the_last_lines_come_after_the_end},
            {"a_restart_keeps_the_open_page", t_a_restart_keeps_the_open_page},
            {"the_card_s_own_run_keeps_its_lines", t_the_card_s_own_run_keeps_its_lines},
            {"an_unknown_run_has_no_lines", t_an_unknown_run_has_no_lines})
