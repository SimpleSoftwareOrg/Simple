#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_output/tests/output_bench.h"

static void t_a_chunk_is_counted_once_when_stored(ctest_t *test) {
    run_output_indexed first = {.run_id = 7u, .index = 0u, .lines = 2u, .stream = PROC_STREAM_STDOUT, .open = 1u};
    run_output_indexed second = {.run_id = 7u, .index = 1u, .lines = 1u, .stream = PROC_STREAM_STDOUT};
    CHECK(test, output_bench_open());
    output_bench_hash(output_bench_put("a\nb\nc", 5u), first.hash);
    output_bench_hash(output_bench_put("d\n", 2u), second.hash);
    CHECK_EQ_I64(test, output_bench_stored(7u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 1u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_INDEXED, &first, sizeof first));
    CHECK_EQ_I64(test, output_bench_stored(7u, PROC_STREAM_STDOUT, 1u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 1u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_INDEXED, &second, sizeof second));
    CHECK_EQ_U64(test, output_bench_stream(7u, PROC_STREAM_STDOUT)->count, 2u);
    CHECK_EQ_U64(test, output_bench_stream(7u, PROC_STREAM_STDOUT)->chunks[0].lines, 2u);
    CHECK_EQ_U64(test, run_output_total(output_bench_stream(7u, PROC_STREAM_STDOUT)), 3u);
}

static void t_streams_are_kept_apart(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("x\n", 2u), 0u);
    CHECK_EQ_U64(test, output_bench_put("y\nz\n", 4u), 1u);
    CHECK_EQ_I64(test, output_bench_stored(4u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, output_bench_stored(4u, PROC_STREAM_STDERR, 0u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_output_total(output_bench_stream(4u, PROC_STREAM_STDOUT)), 1u);
    CHECK_EQ_U64(test, run_output_total(output_bench_stream(4u, PROC_STREAM_STDERR)), 2u);
    CHECK_EQ_U64(test, run_output_slot(output_bench_index(), 4u), 0u);
    CHECK_EQ_U64(test, output_bench_index()->next_order, 1u);
}

static void t_a_lost_blob_is_marked_missing(ctest_t *test) {
    run_output_indexed lost = {.run_id = 6u, .stream = PROC_STREAM_STDOUT, .open = 1u, .missing = 1u};
    CHECK(test, output_bench_open());
    output_bench_hash(output_bench_put("q\n", 2u), lost.hash);
    output_bench_lose(0u);
    CHECK_EQ_I64(test, output_bench_stored(6u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 1u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_INDEXED, &lost, sizeof lost));
    CHECK_EQ_U64(test, output_bench_stream(6u, PROC_STREAM_STDOUT)->chunks[0].missing, 1u);
}

static void t_the_oldest_run_is_dropped_past_eight_runs(ctest_t *test) {
    run_output_dropped dropped = {.run_id = 1u, .lines = 2u, .chunks = 1u, .reason = RUN_OUTPUT_DROP_RUN};
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\nb\n", 4u), 0u);
    for (uint64_t run_id = 1u; run_id <= RUN_OUTPUT_RUNS; run_id++) {
        CHECK_EQ_I64(test, output_bench_stored(run_id, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
        CHECK_EQ_U64(test, output_bench_count(), 1u);
    }
    CHECK_EQ_I64(test, output_bench_stored(9u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 2u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_DROPPED, &dropped, sizeof dropped));
    CHECK(test, run_output_find(output_bench_index(), 1u) == NULL);
    CHECK(test, run_output_find(output_bench_index(), 2u) != NULL);
    CHECK(test, run_output_find(output_bench_index(), 9u) != NULL);
    CHECK_EQ_U64(test, output_bench_index()->dropped, 1u);
}

static void t_the_oldest_chunk_is_dropped_past_48_chunks(ctest_t *test) {
    run_output_dropped dropped = {.run_id = 5u, .lines = 1u, .chunks = 1u, .stream = PROC_STREAM_STDOUT,
                                  .reason = RUN_OUTPUT_DROP_CHUNK};
    const run_output_stream *stream;
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\n", 2u), 0u);
    for (uint32_t index = 0; index < RUN_OUTPUT_CHUNKS; index++) {
        CHECK_EQ_I64(test, output_bench_stored(5u, PROC_STREAM_STDOUT, index, 0u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, output_bench_stored(5u, PROC_STREAM_STDOUT, RUN_OUTPUT_CHUNKS, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 2u);
    CHECK(test, output_bench_is(0u, RUN_OUTPUT_DROPPED, &dropped, sizeof dropped));
    stream = output_bench_stream(5u, PROC_STREAM_STDOUT);
    CHECK_EQ_U64(test, stream->count, RUN_OUTPUT_CHUNKS);
    CHECK_EQ_U64(test, stream->kept_from, 1u);
    CHECK_EQ_U64(test, stream->dropped_chunks, 1u);
    CHECK_EQ_U64(test, run_output_total(stream), 49u);
}

static void t_steps_and_helpers_are_not_indexed(ctest_t *test) {
    CHECK(test, output_bench_open());
    CHECK_EQ_U64(test, output_bench_put("a\nb\n", 4u), 0u);
    CHECK_EQ_I64(test, output_bench_stored(((uint64_t)1 << 62) | 5u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 0u);
    CHECK_EQ_I64(test, output_bench_stored(((uint64_t)1 << 63) | 5u, PROC_STREAM_STDOUT, 0u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, output_bench_count(), 0u);
}

CTEST_SUITE("run_output_index",
            {"a_chunk_is_counted_once_when_stored", t_a_chunk_is_counted_once_when_stored},
            {"streams_are_kept_apart", t_streams_are_kept_apart},
            {"a_lost_blob_is_marked_missing", t_a_lost_blob_is_marked_missing},
            {"the_oldest_run_is_dropped_past_eight_runs", t_the_oldest_run_is_dropped_past_eight_runs},
            {"the_oldest_chunk_is_dropped_past_48_chunks", t_the_oldest_chunk_is_dropped_past_48_chunks},
            {"steps_and_helpers_are_not_indexed", t_steps_and_helpers_are_not_indexed})
