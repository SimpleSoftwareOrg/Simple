#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_output/tests/output_bench.h"

static char thousand[10001];
static char long_line[2004];
static run_output_window window;
static const char *text;

static bool open_thousand(void) {
    bool opened = output_bench_open();
    for (uint32_t line = 0; line < 1000u; line++) (void)snprintf(thousand + line * 10u, 11u, "line %04u\n", line);
    (void)output_bench_put(thousand, 3333u);
    (void)output_bench_put(thousand + 3333, 3333u);
    (void)output_bench_put(thousand + 6666, 3334u);
    for (uint32_t chunk = 0; chunk < 3u; chunk++) {
        opened = opened && output_bench_stored(7u, PROC_STREAM_STDOUT, chunk, chunk) == EVTEST_OK;
    }
    return opened;
}

static bool lines_are(uint32_t first, uint32_t count) {
    char line[16];
    for (uint32_t index = 0; index < count; index++) {
        (void)snprintf(line, sizeof line, "line %04u\n", first + index);
        if (memcmp(text + index * 10u, line, 10u) != 0) return false;
    }
    return window.count == count && window.text_bytes == count * 10u;
}

static bool ask(uint64_t run_id, uint64_t first, uint32_t count, bool from_end) {
    run_output_wanted wanted = {.run_id = run_id, .first = first, .count = count, .stream = PROC_STREAM_STDOUT,
                                .from_end = from_end ? 1u : 0u};
    return output_bench_ask(&wanted) == EVTEST_OK && output_bench_window(&window, &text);
}

static bool stored_runs(uint64_t from, uint64_t last, uint32_t blob) {
    bool sent = true;
    for (uint64_t run_id = from; run_id <= last; run_id++) {
        sent = sent && output_bench_stored(run_id, PROC_STREAM_STDOUT, 0u, blob) == EVTEST_OK;
    }
    return sent;
}

static void t_the_tail_of_a_thousand_lines(ctest_t *test) {
    const run_output_stream *stream;
    CHECK(test, open_thousand());
    stream = output_bench_stream(7u, PROC_STREAM_STDOUT);
    CHECK_EQ_U64(test, stream->chunks[0].lines, 333u);
    CHECK_EQ_U64(test, stream->chunks[1].lines, 333u);
    CHECK_EQ_U64(test, stream->chunks[2].lines, 334u);
    CHECK_EQ_U64(test, run_output_total(stream), 1000u);
    CHECK(test, ask(7u, 0u, 10u, true));
    CHECK_EQ_U64(test, window.first, 990u);
    CHECK_EQ_U64(test, window.total, 1000u);
    CHECK_EQ_U64(test, window.kept_from, 0u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK(test, lines_are(990u, 10u));
}

static void t_a_line_split_across_two_chunks(ctest_t *test) {
    CHECK(test, open_thousand());
    CHECK(test, ask(7u, 330u, 6u, false));
    CHECK_EQ_U64(test, window.first, 330u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK(test, lines_are(330u, 6u));
    CHECK(test, ask(7u, 664u, 4u, false));
    CHECK(test, lines_are(664u, 4u));
}

static void t_lines_from_the_start(ctest_t *test) {
    CHECK(test, open_thousand());
    CHECK(test, ask(7u, 0u, RUN_OUTPUT_LINES_MAX, false));
    CHECK_EQ_U64(test, window.first, 0u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK(test, lines_are(0u, RUN_OUTPUT_LINES_MAX));
    CHECK(test, ask(7u, 999u, 5u, false));
    CHECK(test, lines_are(999u, 1u));
    CHECK(test, ask(7u, 1000u, 5u, false));
    CHECK_EQ_U64(test, window.count, 0u);
}

static void t_a_window_past_two_chunks_is_cut(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\nb\n", 4u), 0u);
    CHECK_EQ_U64(test, output_bench_put("c\nd\n", 4u), 1u);
    CHECK_EQ_U64(test, output_bench_put("e\nf\n", 4u), 2u);
    for (uint32_t chunk = 0; chunk < 3u; chunk++) {
        CHECK_EQ_I64(test, output_bench_stored(8u, PROC_STREAM_STDOUT, chunk, chunk), EVTEST_OK);
    }
    CHECK(test, ask(8u, 0u, 6u, false));
    CHECK_EQ_U64(test, window.total, 6u);
    CHECK_EQ_U64(test, window.count, 4u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_CUT);
    CHECK(test, window.text_bytes == 8u && memcmp(text, "a\nb\nc\nd\n", 8) == 0);
    CHECK(test, ask(8u, 4u, 6u, false));
    CHECK_EQ_U64(test, window.count, 2u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK(test, window.text_bytes == 4u && memcmp(text, "e\nf\n", 4) == 0);
}

static void t_the_tail_of_a_run_with_no_output(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_I64(test, output_bench_want_run(1000u), EVTEST_OK);
    CHECK(test, ask(1000u, 0u, 10u, true));
    CHECK_EQ_U64(test, window.run_id, 1000u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK_EQ_U64(test, window.count, 0u);
    CHECK_EQ_U64(test, window.total, 0u);
    CHECK_EQ_U64(test, window.text_bytes, 0u);
    CHECK(test, ask(2000u, 0u, 10u, true));
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_UNKNOWN);
    CHECK_EQ_U64(test, window.count, 0u);
}

static void t_a_long_line_is_cut_with_a_mark(ctest_t *test) {
    CHECK(test, output_bench_open());
    memset(long_line, 'x', 2000);
    memcpy(long_line + 2000, "\nok\n", 4);
    CHECK_EQ_U64(test, output_bench_put(long_line, sizeof long_line), 0u);
    CHECK_EQ_I64(test, output_bench_stored(9u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK(test, ask(9u, 0u, 2u, false));
    CHECK_EQ_U64(test, window.count, 2u);
    CHECK_EQ_U64(test, window.text_bytes, 1031u);
    CHECK(test, text[0] == 'x' && text[RUN_OUTPUT_LINE_MAX - 1] == 'x');
    CHECK(test, memcmp(text + RUN_OUTPUT_LINE_MAX, "\xe2\x80\xa6" "\nok\n", 7) == 0);
}

static void t_bytes_are_cleaned_across_chunks(ctest_t *test) {
    static const char first[] = "x\xe2\x82";
    static const char second[] = "\xac" " \x1b[31mred\x1b[0m\r\n\xff" "\n";
    static const char cleaned[] = "x\xe2\x82\xac" " red\n\xef\xbf\xbd" "\n";
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put(first, sizeof first - 1u), 0u);
    CHECK_EQ_U64(test, output_bench_put(second, sizeof second - 1u), 1u);
    CHECK_EQ_I64(test, output_bench_stored(10u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, output_bench_stored(10u, PROC_STREAM_STDOUT, 1u, 1u), EVTEST_OK);
    CHECK(test, ask(10u, 0u, 2u, false));
    CHECK_EQ_U64(test, window.count, 2u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK_EQ_U64(test, window.text_bytes, sizeof cleaned - 1u);
    CHECK(test, memcmp(text, cleaned, sizeof cleaned - 1u) == 0);
}

static void t_a_dropped_run_answers_evicted(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\nb\n", 4u), 0u);
    CHECK_EQ_I64(test, output_bench_want_run(1u), EVTEST_OK);
    CHECK(test, stored_runs(1u, 9u, 0u));
    CHECK(test, run_output_find(output_bench_index(), 1u) == NULL);
    CHECK(test, ask(1u, 0u, 5u, true));
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_EVICTED);
    CHECK_EQ_U64(test, window.count, 0u);
    CHECK(test, ask(2u, 0u, 5u, true));
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_WHOLE);
    CHECK_EQ_U64(test, window.count, 2u);
}

static void t_old_chunks_leave_the_front(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\n", 2u), 0u);
    for (uint32_t index = 0; index <= RUN_OUTPUT_CHUNKS; index++) {
        CHECK_EQ_I64(test, output_bench_stored(5u, PROC_STREAM_STDOUT, index, 0u), EVTEST_OK);
    }
    CHECK(test, ask(5u, 0u, 2u, false));
    CHECK_EQ_U64(test, window.first, 1u);
    CHECK_EQ_U64(test, window.kept_from, 1u);
    CHECK_EQ_U64(test, window.total, 49u);
    CHECK_EQ_U64(test, window.count, 2u);
    CHECK(test, window.text_bytes == 4u && memcmp(text, "a\na\n", 4) == 0);
}

static void t_a_lost_blob_answers_missing(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("m\n", 2u), 0u);
    output_bench_lose(0u);
    CHECK_EQ_I64(test, output_bench_stored(12u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK(test, ask(12u, 0u, 1u, false));
    CHECK_EQ_U64(test, window.total, 1u);
    CHECK_EQ_U64(test, window.count, 0u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_MISSING);
}

static void t_the_answer_names_the_chunks_it_reads(ctest_t *test) {
    run_output_read read = {.run_id = 7u, .first = 330u, .count = 6u, .stream = PROC_STREAM_STDOUT};
    output_bench_hash(0u, read.hashes);
    output_bench_hash(1u, read.hashes + RUN_OUTPUT_HASH_BYTES);
    CHECK(test, open_thousand());
    CHECK(test, ask(7u, 330u, 6u, false));
    CHECK_EQ_U64(test, output_bench_count(), 2u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_READ, &read, sizeof read));
    CHECK(test, ask(99u, 0u, 6u, false));
    CHECK_EQ_U64(test, output_bench_count(), 1u);
    CHECK_EQ_U64(test, window.status, RUN_OUTPUT_UNKNOWN);
}

CTEST_SUITE("run_output_window",
            {"the_tail_of_a_thousand_lines", t_the_tail_of_a_thousand_lines},
            {"a_line_split_across_two_chunks", t_a_line_split_across_two_chunks},
            {"lines_from_the_start", t_lines_from_the_start},
            {"a_window_past_two_chunks_is_cut", t_a_window_past_two_chunks_is_cut},
            {"the_tail_of_a_run_with_no_output", t_the_tail_of_a_run_with_no_output},
            {"a_long_line_is_cut_with_a_mark", t_a_long_line_is_cut_with_a_mark},
            {"bytes_are_cleaned_across_chunks", t_bytes_are_cleaned_across_chunks},
            {"a_dropped_run_answers_evicted", t_a_dropped_run_answers_evicted},
            {"old_chunks_leave_the_front", t_old_chunks_leave_the_front},
            {"a_lost_blob_answers_missing", t_a_lost_blob_answers_missing},
            {"the_answer_names_the_chunks_it_reads", t_the_answer_names_the_chunks_it_reads})
