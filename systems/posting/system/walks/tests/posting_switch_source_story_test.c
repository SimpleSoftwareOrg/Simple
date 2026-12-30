#include "ctest/ctest.h"
#include "posting_switch_source_proof.h"
#include "posting_switch_source_story.h"
#include "systems/posting/shared/switch_list/switch_list.h"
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

static void posting_switch_source_rows_limit(ctest_t *test) {
    CHECK_EQ_U64(test, posting_switch_source_proof_row_page(64u), 0u);
    CHECK_EQ_U64(test, posting_switch_source_proof_row_page(65u), 1u);
}

static void posting_switch_source_calls_limit(ctest_t *test) {
    CHECK_EQ_U64(test, posting_switch_source_proof_call_page(128u), 0u);
    CHECK_EQ_U64(test, posting_switch_source_proof_call_page(129u), 1u);
}

static void posting_switch_source_match_rule(ctest_t *test) {
    CHECK(test, posting_switch_source_proof_call_matches_case(SWITCH_LIST_NEW_POST, 1u, SWITCH_LIST_NEW_POST, 1u));
    CHECK(test, !posting_switch_source_proof_call_matches_case(SWITCH_LIST_NEW_POST, 1u, SWITCH_LIST_NEW_POST, 2u));
    CHECK(test, posting_switch_source_proof_call_matches_case(SWITCH_LIST_NEW_TEXT, 3u, SWITCH_LIST_NEW_TEXT, 3u));
    CHECK(test, !posting_switch_source_proof_call_matches_case(SWITCH_LIST_NEW_TEXT, 3u, SWITCH_LIST_NEW_TEXT, 4u));
    CHECK(test, posting_switch_source_proof_call_matches_case(SWITCH_LIST_DELETION, 3u, SWITCH_LIST_DELETION, 4u));
    CHECK(test, !posting_switch_source_proof_call_matches_case(SWITCH_LIST_NEW_POST, 1u, SWITCH_LIST_NEW_TEXT, 1u));
}

CTEST_SUITE("posting_switch_source_story",
    {"planned_withdrawn", posting_switch_source_story_planned_withdrawn},
    {"planned_corrected", posting_switch_source_story_planned_corrected},
    {"key_stopped", posting_switch_source_story_key_stopped},
    {"rows_limit", posting_switch_source_rows_limit},
    {"calls_limit", posting_switch_source_calls_limit},
    {"match_rule", posting_switch_source_match_rule})
