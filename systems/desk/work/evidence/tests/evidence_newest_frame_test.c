#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

enum {
    NEWEST_RUN = 7,
    NEWEST_OTHER_RUN = 8,
    NEWEST_UNKNOWN_RUN = 9,
    NEWEST_FRAMES = 100
};

static evidence_state newest_state;

static void newest_put_frame(uint32_t place, uint32_t run_id, uint64_t order_seq, uint8_t hash_seed) {
    newest_state.frames[place] = (evidence_frame){.order_seq = order_seq, .run_id = run_id, .used = 1u};
    evidence_bench_fill(newest_state.frames[place].frame_hash, WORK_HASH_BYTES, hash_seed);
}

static void newest_check(ctest_t *test, uint32_t run_id, uint8_t hash_seed) {
    uint8_t expected[WORK_HASH_BYTES];
    uint8_t hash[WORK_HASH_BYTES] = {0};
    evidence_bench_fill(expected, WORK_HASH_BYTES, hash_seed);
    CHECK(test, evidence_newest_frame(&newest_state, run_id, hash));
    CHECK_EQ_MEM(test, hash, WORK_HASH_BYTES, expected, WORK_HASH_BYTES);
}

static void t_newest_frame_of_a_long_run(ctest_t *test) {
    memset(&newest_state, 0, sizeof newest_state);
    for (uint32_t index = 0; index < NEWEST_FRAMES; index++) {
        newest_put_frame(index, NEWEST_RUN, index + 1u, (uint8_t)(index + 1u));
    }
    newest_check(test, NEWEST_RUN, NEWEST_FRAMES);
}

static void t_newest_frame_goes_by_order_not_by_place(ctest_t *test) {
    memset(&newest_state, 0, sizeof newest_state);
    newest_put_frame(0, NEWEST_RUN, 50, 1);
    newest_put_frame(1, NEWEST_RUN, 20, 2);
    newest_put_frame(EVIDENCE_MAX_FRAMES - 1, NEWEST_OTHER_RUN, 90, 3);
    newest_check(test, NEWEST_RUN, 1);
    newest_check(test, NEWEST_OTHER_RUN, 3);
}

static void t_newest_frame_is_no_verifier_exchange(ctest_t *test) {
    memset(&newest_state, 0, sizeof newest_state);
    newest_put_frame(3, NEWEST_RUN, 10, 4);
    newest_state.exchanges[0] = (evidence_exchange){.order_seq = 11, .run_id = NEWEST_RUN, .used = 1u};
    evidence_bench_fill(newest_state.exchanges[0].frame_hash, WORK_HASH_BYTES, 5);
    newest_check(test, NEWEST_RUN, 4);
}

static void t_newest_frame_refusals_leave_the_hash(ctest_t *test) {
    uint8_t hash[WORK_HASH_BYTES];
    uint8_t before[WORK_HASH_BYTES];
    memset(hash, 0xA5, sizeof hash);
    memset(before, 0xA5, sizeof before);
    memset(&newest_state, 0, sizeof newest_state);
    newest_put_frame(0, NEWEST_RUN, 1, 1);
    CHECK(test, !evidence_newest_frame(NULL, NEWEST_RUN, hash));
    CHECK(test, !evidence_newest_frame(&newest_state, NEWEST_RUN, NULL));
    CHECK(test, !evidence_newest_frame(&newest_state, NEWEST_UNKNOWN_RUN, hash));
    CHECK_EQ_MEM(test, hash, sizeof hash, before, sizeof before);
}

CTEST_SUITE("evidence_newest_frame",
            {"newest_frame_of_a_long_run", t_newest_frame_of_a_long_run},
            {"newest_frame_goes_by_order_not_by_place", t_newest_frame_goes_by_order_not_by_place},
            {"newest_frame_is_no_verifier_exchange", t_newest_frame_is_no_verifier_exchange},
            {"newest_frame_refusals_leave_the_hash", t_newest_frame_refusals_leave_the_hash})
