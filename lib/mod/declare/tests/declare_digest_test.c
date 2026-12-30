#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { ROUNDS = 3, SMALL_TOOLS = 3, CHANGED = 13 };

static declare_progress edited;

static void accept_every_tool(ctest_t *test, bench_set set, uint16_t count) {
    CHECK(test, bench_begin(set));
    for (uint32_t round = 0; round < ROUNDS; round++) {
        CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    }
    for (uint16_t row = 0; row < count; row++) CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, row, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK_EQ_U64(test, bench_waiting(), 0);
}

static void t_a_tick_without_a_change_writes_and_hashes_no_row(ctest_t *test) {
    accept_every_tool(test, BENCH_MANY, BENCH_MANY_TOOLS);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), 0);
    CHECK_EQ_U64(test, bench_written(), 0);
}

static void t_rows_without_a_digest_are_still_compared_at_a_tick(ctest_t *test) {
    accept_every_tool(test, BENCH_SMALL, SMALL_TOOLS);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), 0);
    CHECK(test, bench_written() > 0u);
}

static void t_a_row_accepted_with_another_hash_is_sent_at_the_tick(ctest_t *test) {
    accept_every_tool(test, BENCH_MANY, BENCH_MANY_TOOLS);
    memcpy(&edited, bench_progress(), sizeof edited);
    edited.rows[CHANGED].hash[DECLARE_HASH_BYTES - 1] ^= 1u;
    CHECK_EQ_I64(test, evtest_kit_preset(declare_bench_kit(), "declare.progress", &edited, sizeof edited), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, CHANGED));
}

static void t_a_start_compares_every_row_with_its_text(ctest_t *test) {
    accept_every_tool(test, BENCH_MANY, BENCH_MANY_TOOLS);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, mod_declare_bench_sent(), 0);
    CHECK(test, bench_written() > 0u);
}

CTEST_SUITE("declare_digest",
            {"a_tick_without_a_change_writes_and_hashes_no_row", t_a_tick_without_a_change_writes_and_hashes_no_row},
            {"rows_without_a_digest_are_still_compared_at_a_tick", t_rows_without_a_digest_are_still_compared_at_a_tick},
            {"a_row_accepted_with_another_hash_is_sent_at_the_tick", t_a_row_accepted_with_another_hash_is_sent_at_the_tick},
            {"a_start_compares_every_row_with_its_text", t_a_start_compares_every_row_with_its_text})
