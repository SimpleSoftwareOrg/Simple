#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "posting_switch_source_proof.h"
#include "posting_switch_source_wait.h"

static void posting_switch_source_case_0(ctest_t *test) {
    posting_switch_source_proof_case(test, 0u);
}
static void posting_switch_source_case_1(ctest_t *test) {
    posting_switch_source_proof_case(test, 1u);
}
static void posting_switch_source_case_2(ctest_t *test) {
    posting_switch_source_proof_case(test, 2u);
}
static void posting_switch_source_case_3(ctest_t *test) {
    posting_switch_source_proof_case(test, 3u);
}
static void posting_switch_source_case_4(ctest_t *test) {
    posting_switch_source_proof_case(test, 4u);
}
static void posting_switch_source_case_5(ctest_t *test) {
    posting_switch_source_proof_case(test, 5u);
}
static void posting_switch_source_case_6(ctest_t *test) {
    posting_switch_source_proof_case(test, 6u);
}
static void posting_switch_source_case_7(ctest_t *test) {
    posting_switch_source_proof_case(test, 7u);
}
static void posting_switch_source_case_8(ctest_t *test) {
    posting_switch_source_proof_case(test, 8u);
}
static void posting_switch_source_case_9(ctest_t *test) {
    posting_switch_source_proof_case(test, 9u);
}
static void posting_switch_source_case_10(ctest_t *test) {
    posting_switch_source_proof_case(test, 10u);
}
static void posting_switch_source_case_11(ctest_t *test) {
    posting_switch_source_proof_case(test, 11u);
}
static void posting_switch_source_case_12(ctest_t *test) {
    posting_switch_source_proof_case(test, 12u);
}
static void posting_switch_source_case_13(ctest_t *test) {
    posting_switch_source_proof_case(test, 13u);
}
static void posting_switch_source_case_14(ctest_t *test) {
    posting_switch_source_proof_case(test, 14u);
}
static void posting_switch_source_case_15(ctest_t *test) {
    posting_switch_source_proof_case(test, 15u);
}
static void posting_switch_source_case_16(ctest_t *test) {
    posting_switch_source_proof_case(test, 16u);
}
static void posting_switch_source_case_17(ctest_t *test) {
    posting_switch_source_proof_case(test, 17u);
}
static void posting_switch_source_case_18(ctest_t *test) {
    posting_switch_source_proof_case(test, 18u);
}
static void posting_switch_source_case_19(ctest_t *test) {
    posting_switch_source_proof_case(test, 19u);
}
static void posting_switch_source_case_20(ctest_t *test) {
    posting_switch_source_proof_case(test, 20u);
}
static void posting_switch_source_case_21(ctest_t *test) {
    posting_switch_source_proof_case(test, 21u);
}

static void posting_switch_source_wait_disabled(ctest_t *test) {
    posting_switch_source_wait_cause(test, POSTING_SWITCH_WAIT_DISABLED);
}

static void posting_switch_source_wait_quiet(ctest_t *test) {
    posting_switch_source_wait_cause(test, POSTING_SWITCH_WAIT_QUIET);
}

static void posting_switch_source_wait_long(ctest_t *test) {
    posting_switch_source_wait_cause(test, POSTING_SWITCH_WAIT_TOO_LONG);
}

static void posting_switch_source_wait_key(ctest_t *test) {
    posting_switch_source_wait_cause(test, POSTING_SWITCH_WAIT_KEY);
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

CTEST_SUITE("posting_switch_source",
    {"case_0", posting_switch_source_case_0},
    {"case_1", posting_switch_source_case_1},
    {"case_2", posting_switch_source_case_2},
    {"case_3", posting_switch_source_case_3},
    {"case_4", posting_switch_source_case_4},
    {"case_5", posting_switch_source_case_5},
    {"case_6", posting_switch_source_case_6},
    {"case_7", posting_switch_source_case_7},
    {"case_8", posting_switch_source_case_8},
    {"case_9", posting_switch_source_case_9},
    {"case_10", posting_switch_source_case_10},
    {"case_11", posting_switch_source_case_11},
    {"case_12", posting_switch_source_case_12},
    {"case_13", posting_switch_source_case_13},
    {"case_14", posting_switch_source_case_14},
    {"case_15", posting_switch_source_case_15},
    {"case_16", posting_switch_source_case_16},
    {"case_17", posting_switch_source_case_17},
    {"case_18", posting_switch_source_case_18},
    {"case_19", posting_switch_source_case_19},
    {"case_20", posting_switch_source_case_20},
    {"case_21", posting_switch_source_case_21},
    {"wait_disabled", posting_switch_source_wait_disabled},
    {"wait_quiet", posting_switch_source_wait_quiet},
    {"wait_long", posting_switch_source_wait_long},
    {"wait_key", posting_switch_source_wait_key},
    {"rows_limit", posting_switch_source_rows_limit},
    {"calls_limit", posting_switch_source_calls_limit},
    {"match_rule", posting_switch_source_match_rule})
