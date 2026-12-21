#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

static verify_client_bench verify_client_selector_bench;
static uint8_t verify_client_selector_hash_a[WORK_HASH_BYTES];
static uint8_t verify_client_selector_hash_b[WORK_HASH_BYTES];
static work_screen_check verify_client_selector_record;
static uint8_t verify_client_selector_zero[WORK_HASH_BYTES];

static void verify_client_selector_make_record(uint16_t step_index) {
    memset(&verify_client_selector_record, 0, sizeof verify_client_selector_record);
    verify_client_selector_record.step_index = step_index;
    verify_client_selector_record.kind = WORK_SCREEN_KIND_HASH;
    verify_client_selector_record.left = 10u;
    verify_client_selector_record.top = 20u;
    verify_client_selector_record.width = 100u;
    verify_client_selector_record.height = 80u;
    verify_client_bench_fill(verify_client_selector_record.ref_hash, WORK_HASH_BYTES, 41u);
}

static void t_verify_client_checks_loaded_hash_and_found_flag(ctest_t *test) {
    uint8_t loaded[WORK_HASH_BYTES];
    verify_client_bench_fill(verify_client_selector_hash_a, WORK_HASH_BYTES, 17u);
    verify_client_bench_fill(verify_client_selector_hash_b, WORK_HASH_BYTES, 29u);
    CHECK(test, verify_client_bench_open(&verify_client_selector_bench, NULL));
    CHECK(test, !verify_client_checks_loaded(verify_client_bench_state(&verify_client_selector_bench),
                                             loaded));
    CHECK_EQ_MEM(test, loaded, WORK_HASH_BYTES, verify_client_selector_zero, WORK_HASH_BYTES);
    verify_client_selector_make_record(2u);
    CHECK(test, verify_client_bench_screen_checks(&verify_client_selector_bench,
                                                  verify_client_selector_hash_a,
                                                  &verify_client_selector_record, 1u));
    CHECK(test, verify_client_checks_loaded(verify_client_bench_state(&verify_client_selector_bench),
                                            loaded));
    CHECK_EQ_MEM(test, loaded, WORK_HASH_BYTES, verify_client_selector_hash_a, WORK_HASH_BYTES);
    verify_client_selector_make_record(3u);
    CHECK(test, verify_client_bench_screen_checks(&verify_client_selector_bench,
                                                  verify_client_selector_hash_b,
                                                  &verify_client_selector_record, 1u));
    CHECK(test, verify_client_checks_loaded(verify_client_bench_state(&verify_client_selector_bench),
                                            loaded));
    CHECK_EQ_MEM(test, loaded, WORK_HASH_BYTES, verify_client_selector_hash_b, WORK_HASH_BYTES);
}

CTEST_SUITE("verify_client_selector",
            {"verify_client_checks_loaded_hash_and_found_flag",
             t_verify_client_checks_loaded_hash_and_found_flag})
