#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_output/tests/output_bench.h"

enum { NEXT_RUN = 7, PIECES = 4, PIECE_FORMS = 6, SEQUENCES = 1296, LONG_LINES = 60, LOST_FORM = 5 };

static char long_piece[LONG_LINES * 2 + 1];
static const char *const forms[PIECE_FORMS] = {"a\n", "b", "c\nd", "e\nf\ng\n", long_piece, "m\n"};

static bool open_sequence(uint32_t sequence) {
    uint32_t rest = sequence;
    bool opened = output_bench_open();
    for (uint32_t index = 0; index < LONG_LINES; index++) memcpy(long_piece + index * 2u, "x\n", 2u);
    for (uint32_t index = 0; index < PIECES; index++) {
        uint32_t form = rest % PIECE_FORMS;
        uint32_t blob = output_bench_put(forms[form], strlen(forms[form]) & UINT32_MAX);
        if (form == LOST_FORM) output_bench_lose(blob);
        opened = opened && output_bench_stored(NEXT_RUN, PROC_STREAM_STDOUT, index, blob) == EVTEST_OK;
        rest /= PIECE_FORMS;
    }
    return opened;
}

static bool next_is_after_the_answer(uint64_t first) {
    const run_output_stream *stream = output_bench_stream(NEXT_RUN, PROC_STREAM_STDOUT);
    run_output_wanted wanted = {.run_id = NEXT_RUN, .first = first, .count = RUN_OUTPUT_LINES_MAX, .stream = PROC_STREAM_STDOUT};
    uint64_t next = run_output_next(stream, first);
    run_output_window window;
    const char *text;
    if (output_bench_ask(&wanted) != EVTEST_OK || !output_bench_window(&window, &text)) return false;
    return next == window.first + (window.count == 0u ? 1u : window.count);
}

static bool walk(uint64_t start) {
    const run_output_stream *stream = output_bench_stream(NEXT_RUN, PROC_STREAM_STDOUT);
    uint64_t total = run_output_total(stream);
    for (uint64_t from = start; from < total; from = run_output_next(stream, from)) {
        if (!next_is_after_the_answer(from)) return false;
    }
    return true;
}

static void t_the_next_line_is_the_one_after_the_answer(ctest_t *test) {
    for (uint32_t sequence = 0; sequence < SEQUENCES; sequence++) {
        CHECK(test, open_sequence(sequence));
        uint64_t total = run_output_total(output_bench_stream(NEXT_RUN, PROC_STREAM_STDOUT));
        CHECK(test, walk(0) && walk(1) && walk(total > RUN_OUTPUT_LINES_MAX ? total - RUN_OUTPUT_LINES_MAX : 2u));
    }
}

static void t_lines_that_were_dropped_are_passed_over(ctest_t *test) {
    CHECK(test, output_bench_open());
    uint32_t blob = output_bench_put("a\n", 2u);
    for (uint32_t index = 0; index < RUN_OUTPUT_CHUNKS + 2u; index++) {
        CHECK_EQ_I64(test, output_bench_stored(NEXT_RUN, PROC_STREAM_STDOUT, index, blob), EVTEST_OK);
    }
    CHECK_EQ_U64(test, run_output_next(output_bench_stream(NEXT_RUN, PROC_STREAM_STDOUT), 0), 4u);
    CHECK(test, next_is_after_the_answer(0));
}

CTEST_SUITE("run_output_next",
            {"the_next_line_is_the_one_after_the_answer", t_the_next_line_is_the_one_after_the_answer},
            {"lines_that_were_dropped_are_passed_over", t_lines_that_were_dropped_are_passed_over})
