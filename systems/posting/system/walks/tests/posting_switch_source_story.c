#include "posting_switch_source_story.h"

#include "posting_switch_source_proof.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    STORY_KEY_DRIVER_NO_SECRET = 6,
    STORY_KEY_STEPS = 16,
    STORY_KEY_SETTLE_TURNS = 8
};

static void posting_switch_source_story_answer_refused(ctest_t *test) {
    const e2e_answer_spec no_key = {.status = 0u, .outcome = STORY_KEY_DRIVER_NO_SECRET, .exchanged = 0u, .body = ""};
    const uint64_t go_seq = walk_now()->call.go_seq;
    walk_lose_the_call(0u);
    CHECK_EQ_I64(test, walk_answer_to(go_seq, &no_key), EVSTEP_DONE);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3u);
    walk_read_log();
}

static void posting_switch_source_story_settle_refused(ctest_t *test) {
    for (uint32_t turn = 0u; turn < STORY_KEY_SETTLE_TURNS && walk_now()->call.is_open != 0u; turn++) {
        posting_switch_source_story_answer_refused(test);
        walk_pass(0u);
    }
}

static bool posting_switch_source_story_refused_days(ctest_t *test) {
    for (uint32_t step = 0u; step < STORY_KEY_STEPS; step++) {
        walk_run();
        posting_switch_source_story_settle_refused(test);
    }
    return posting_bench_sync(approval_kit_bench())->channels[walk_now()->channel - 1u].halted != 0u;
}

static void posting_switch_source_story_switch_on(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 1u), EVSTEP_DONE);
    walk_read_log();
}

void posting_switch_source_story_key(ctest_t *test) {
    uint32_t offset;
    posting_switch_source_proof_reset();
    CHECK(test, posting_switch_source_proof_begin(test, ""));
    CHECK(test, posting_switch_source_story_refused_days(test));
    posting_switch_source_proof_read(test);
    offset = approval_kit_bench()->area.used;
    posting_switch_source_proof_after_with(test, offset, posting_switch_source_story_switch_on);
    posting_switch_source_proof_check(test);
}
