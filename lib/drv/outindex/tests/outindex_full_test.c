#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_kit.h"

enum { MANY = 100000, LATER = 496009 };

static outindex_result results[OUTINDEX_KEYS + 1];
static outindex_digest keys[OUTINDEX_KEYS + 1];

static void make_results(void) {
    for (uint64_t number = 0; number <= OUTINDEX_KEYS; number++) {
        results[number] = outkit_result(number);
        keys[number] = results[number].key;
    }
}

static uint64_t missing(size_t process, uint64_t from, uint64_t end) {
    uint64_t count = 0;
    for (uint64_t number = from; number < end; number++) count += outkit_finds(process, number) ? 0u : 1u;
    return count;
}

static void t_the_last_key_fits_and_the_next_is_refused(ctest_t *test) {
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_KEYS - 1), OUTINDEX_OK);
    const outindex_result twice[] = {results[OUTINDEX_KEYS - 1], results[OUTINDEX_KEYS - 1], results[0]};
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), twice, 3), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_KEYS + 1), OUTINDEX_FULL);
    CHECK_EQ_U64(test, outindex_count(outkit_index(0)), OUTINDEX_KEYS);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK_EQ_U64(test, missing(1, 0, OUTINDEX_KEYS), 0);
    CHECK_EQ_I64(test, outindex_drop(outkit_index(1), keys, 1), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(1, OUTINDEX_KEYS), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, OUTINDEX_KEYS) && !outkit_finds(1, 0));
    CHECK_EQ_I64(test, outkit_add(1, 0), OUTINDEX_FULL);
    CHECK_EQ_I64(test, outindex_use(outkit_index(1), keys, OUTINDEX_KEYS + 1, LATER), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_drop(outkit_index(1), keys, OUTINDEX_KEYS), OUTINDEX_OK);
    CHECK_EQ_U64(test, outindex_count(outkit_index(1)), 1);
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK(test, outkit_finds(0, OUTINDEX_KEYS) && outindex_count(outkit_index(0)) == 1u);
}

static void t_a_batch_that_does_not_fit_keeps_its_first_part(ctest_t *test) {
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_KEYS + 1), OUTINDEX_FULL);
    CHECK_EQ_U64(test, missing(0, 0, OUTINDEX_KEYS), 0);
    CHECK(test, !outkit_finds(0, OUTINDEX_KEYS));
}

static void t_a_failed_write_near_the_end_is_said(ctest_t *test) {
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_KEYS - 1), OUTINDEX_OK);
    const outindex_result twice[] = {results[OUTINDEX_KEYS - 1], results[OUTINDEX_KEYS - 1]};
    CHECK(test, outkit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), twice, 2), OUTINDEX_FAILED);
    CHECK(test, !outkit_finds(0, OUTINDEX_KEYS - 1));
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), twice, 2), OUTINDEX_OK);
}

static void t_a_file_with_too_many_keys_is_cut(ctest_t *test) {
    const outindex_digest key = outkit_digest(OUTINDEX_KEYS);
    const ports_kfs_t files = simfs_port(outkit_disk());
    outindex_row row = {.kind = 2, .name = key, .digest = key};
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_KEYS), OUTINDEX_OK);
    const size_t bytes = outkit_size("index");
    outkit_seal(&row);
    CHECK_EQ_I64(test, files.ops->append_sync(files.ctx, core_str_from_cstr("index"), &row, sizeof row), PORTS_KFS_OK);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK_EQ_U64(test, outindex_count(outkit_index(1)), OUTINDEX_KEYS);
    CHECK_EQ_U64(test, outkit_size("index"), bytes);
}

static void t_a_batch_is_one_sync(ctest_t *test) {
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    const uint64_t before = simfs_fsyncs(outkit_disk());
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, OUTINDEX_WINDOW), OUTINDEX_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(outkit_disk()) - before, 1);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results + OUTINDEX_WINDOW, OUTINDEX_WINDOW + 1), OUTINDEX_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(outkit_disk()) - before, 3);
}

static void t_a_hundred_thousand_rows_are_all_there(ctest_t *test) {
    make_results();
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), results, MANY), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(1, MANY), OUTINDEX_OK);
    CHECK_EQ_U64(test, missing(1, 0, MANY + 1), 0);
    CHECK_EQ_I64(test, outkit_open(2), OUTINDEX_OK);
    CHECK_EQ_U64(test, missing(2, 0, MANY + 1), 0);
}

CTEST_SUITE("outindex_full", {"the_last_key_fits_and_the_next_is_refused", t_the_last_key_fits_and_the_next_is_refused},
            {"a_batch_that_does_not_fit_keeps_its_first_part", t_a_batch_that_does_not_fit_keeps_its_first_part},
            {"a_failed_write_near_the_end_is_said", t_a_failed_write_near_the_end_is_said},
            {"a_file_with_too_many_keys_is_cut", t_a_file_with_too_many_keys_is_cut},
            {"a_batch_is_one_sync", t_a_batch_is_one_sync},
            {"a_hundred_thousand_rows_are_all_there", t_a_hundred_thousand_rows_are_all_there})
