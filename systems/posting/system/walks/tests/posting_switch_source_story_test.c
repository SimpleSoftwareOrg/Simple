#include "ctest/ctest.h"
#include "posting_switch_source_proof.h"
#include "posting_switch_source_story.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static void posting_switch_source_story_plain(ctest_t *test, const char *story) {
    uint32_t offset;
    posting_switch_source_proof_reset();
    CHECK(test, posting_switch_source_proof_begin(test, story));
    if (walk_now()->is_off == 0u) CHECK(test, walk_act(test, 's'));
    posting_switch_source_proof_read(test);
    offset = approval_kit_bench()->area.used;
    posting_switch_source_proof_after(test, offset);
    posting_switch_source_proof_check(test);
}

static void posting_switch_source_story_planned_withdrawn(ctest_t *test) {
    posting_switch_source_story_plain(test, "w");
}

static void posting_switch_source_story_planned_corrected(ctest_t *test) {
    posting_switch_source_story_plain(test, "weap");
}

static void posting_switch_source_story_key_stopped(ctest_t *test) {
    posting_switch_source_story_key(test);
}

CTEST_SUITE("posting_switch_source_story",
    {"planned_withdrawn", posting_switch_source_story_planned_withdrawn},
    {"planned_corrected", posting_switch_source_story_planned_corrected},
    {"key_stopped", posting_switch_source_story_key_stopped})
