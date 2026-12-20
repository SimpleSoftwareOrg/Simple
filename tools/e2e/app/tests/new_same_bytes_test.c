#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/samebytes.h"

static char first_buf[SAMEBYTES_OUT_BYTES];
static char second_buf[SAMEBYTES_OUT_BYTES];

static void t_same_bytes(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    bool same;

    CHECK(test, core_buf_init(&first, first_buf, sizeof first_buf));
    CHECK(test, core_buf_init(&second, second_buf, sizeof second_buf));
    CHECK(test, samebytes_run(&first));
    CHECK(test, samebytes_run(&second));
    CHECK(test, first.len > 0);
    same = core_str_eq(core_buf_str(&first), core_buf_str(&second));
    if (!same) {
        fprintf(stderr, "same_bytes mismatch:\n--- first ---\n%s--- second ---\n%s",
                core_buf_cstr(&first), core_buf_cstr(&second));
    }
    CHECK(test, same);
}

static void t_same_bytes_coverage(ctest_t *test) {
    core_buf_t out;
    samebytes_stats stats;

    CHECK(test, core_buf_init(&out, first_buf, sizeof first_buf));
    CHECK(test, samebytes_run_stats(&out, &stats));
    CHECK_EQ_U64(test, stats.starts, 2);
    CHECK(test, stats.outside_calls > 0);
    CHECK(test, stats.icash_calls > 0);
    CHECK(test, stats.d1_calls > 0);
    CHECK(test, stats.viva_calls > 0);
    CHECK(test, stats.blob_calls > 0);
    CHECK_EQ_U64(test, stats.sync1_ok, 1);
    CHECK_EQ_U64(test, stats.sync2_ok, 1);
    CHECK_EQ_U64(test, stats.cash_add_ok, 1);
}

CTEST_SUITE("new_same_bytes", {"same_bytes", t_same_bytes}, {"coverage", t_same_bytes_coverage})
