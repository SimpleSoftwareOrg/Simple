#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/yes_rows/yes_rows.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const uint32_t YES_ROWS_TEST_PERSON = 19u;

static const char *const YES_ROWS_TEST_STALE_WORDS[] = {
    NULL,
    "the event changed after it",
    "the event was removed after it",
    "the event was cancelled after it",
    "a rule for it changed after it",
    "its channel was disabled after it",
    "a person edited it after it"
};

static bool yes_rows_test_clean_clause(const char *clause) {
    return clause != NULL && clause[0] != '\0' && strchr(clause, '.') == NULL;
}

static void yes_rows_test_expect(ctest_t *test, const yes_rows_decision *decision, uint8_t yes) {
    CHECK_EQ_U64(test, decision->yes, yes);
    if (yes == YES_ROWS_ENDED) {
        CHECK(test, yes_rows_test_clean_clause(decision->why));
    } else {
        CHECK(test, decision->why == NULL);
    }
}

typedef struct yes_rows_test_grid {
    uint32_t person;
    uint8_t state;
    uint8_t approve_again;
    uint8_t online_approved;
    uint8_t expected_yes;
    uint8_t reserved[3];
} yes_rows_test_grid;

static void yes_rows_test_grid_run(ctest_t *test, const yes_rows_test_grid *item) {
    uint32_t stale_reason;
    uint32_t approval_why;
    for (stale_reason = 0u; stale_reason <= EDITORIAL_STALE_PERSON_EDITS + 1u; stale_reason++) {
        for (approval_why = 0u; approval_why <= POSTING_APPROVAL_OLD_CAME + 1u; approval_why++) {
            const yes_rows_facts facts = {.yes_us = 1800000000000000, .yes_person = item->person, .state = item->state,
                                          .reason = (uint8_t)stale_reason, .approval_why = (uint8_t)approval_why,
                                          .approve_again = item->approve_again, .online_approved = item->online_approved};
            const yes_rows_decision decision = yes_rows_decide(&facts);
            yes_rows_test_expect(test, &decision, item->expected_yes);
        }
    }
}

static void yes_rows_test_null_facts(ctest_t *test) {
    const yes_rows_decision decision = yes_rows_decide(NULL);
    yes_rows_test_expect(test, &decision, YES_ROWS_NONE);
}

static void yes_rows_test_every_state_and_reason(ctest_t *test) {
    static const yes_rows_test_grid grid[] = {
        {YES_ROWS_TEST_PERSON, 0u, 1u, 1u, YES_ROWS_NONE, {0}},
        {0u, EDITORIAL_POST_DRAFT, 1u, 1u, YES_ROWS_NONE, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_DRAFT, 1u, 1u, YES_ROWS_NONE, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_STALE_STATE, 0u, 0u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_STALE_STATE, 1u, 1u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_REJECTED_STATE, 1u, 1u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_WITHDRAWN_STATE, 1u, 1u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_APPROVED_STATE, 0u, 0u, YES_ROWS_COUNTS, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_APPROVED_STATE, 1u, 0u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_APPROVED_STATE, 1u, 1u, YES_ROWS_COUNTS, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_SCHEDULED_STATE, 0u, 0u, YES_ROWS_COUNTS, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_SCHEDULED_STATE, 1u, 0u, YES_ROWS_ENDED, {0}},
        {YES_ROWS_TEST_PERSON, EDITORIAL_POST_SCHEDULED_STATE, 1u, 1u, YES_ROWS_COUNTS, {0}},
        {YES_ROWS_TEST_PERSON, 7u, 1u, 1u, YES_ROWS_NONE, {0}}
    };
    uint32_t index;
    for (index = 0u; index < sizeof grid / sizeof grid[0]; index++) yes_rows_test_grid_run(test, &grid[index]);
}

static void yes_rows_test_stale_clauses(ctest_t *test) {
    uint32_t reason;
    for (reason = EDITORIAL_STALE_EVENT_CHANGED; reason <= EDITORIAL_STALE_PERSON_EDITS; reason++) {
        const yes_rows_facts facts = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                      .state = EDITORIAL_POST_STALE_STATE, .reason = (uint8_t)reason};
        const yes_rows_decision decision = yes_rows_decide(&facts);
        CHECK_EQ_U64(test, decision.yes, YES_ROWS_ENDED);
        CHECK_EQ_STR(test, decision.why, YES_ROWS_TEST_STALE_WORDS[reason]);
    }
}

static void yes_rows_test_rejected_and_withdrawn(ctest_t *test) {
    const yes_rows_facts rejected = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                     .state = EDITORIAL_POST_REJECTED_STATE};
    const yes_rows_facts withdrawn = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                      .state = EDITORIAL_POST_WITHDRAWN_STATE};
    const yes_rows_decision rejected_decision = yes_rows_decide(&rejected);
    const yes_rows_decision withdrawn_decision = yes_rows_decide(&withdrawn);
    CHECK_EQ_U64(test, rejected_decision.yes, YES_ROWS_ENDED);
    CHECK_EQ_STR(test, rejected_decision.why, "the post was rejected after it");
    CHECK_EQ_U64(test, withdrawn_decision.yes, YES_ROWS_ENDED);
    CHECK_EQ_STR(test, withdrawn_decision.why, "the post was taken back after it");
}

static void yes_rows_test_approval_clauses(ctest_t *test) {
    uint32_t reason;
    for (reason = 0u; reason <= POSTING_APPROVAL_OLD_CAME; reason++) {
        const yes_rows_facts facts = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                      .state = EDITORIAL_POST_SCHEDULED_STATE, .approval_why = (uint8_t)reason,
                                      .approve_again = 1u};
        const yes_rows_decision decision = yes_rows_decide(&facts);
        yes_rows_test_expect(test, &decision, YES_ROWS_ENDED);
    }
    const yes_rows_facts moved = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                  .state = EDITORIAL_POST_APPROVED_STATE, .approval_why = POSTING_APPROVAL_EVENT_MOVED,
                                  .approve_again = 1u};
    const yes_rows_facts setup = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                  .state = EDITORIAL_POST_APPROVED_STATE, .approval_why = POSTING_APPROVAL_SETUP_CHANGED,
                                  .approve_again = 1u};
    const yes_rows_facts unknown = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                    .state = EDITORIAL_POST_APPROVED_STATE, .approval_why = 200u, .approve_again = 1u};
    CHECK_EQ_STR(test, yes_rows_decide(&moved).why, "the event moved after it");
    CHECK_EQ_STR(test, yes_rows_decide(&setup).why, "a setting of the post or its week changed after it");
    CHECK_EQ_STR(test, yes_rows_decide(&unknown).why, "something about it changed after it");
}

static void yes_rows_test_none_has_no_clause(ctest_t *test) {
    const yes_rows_facts zero = {.yes_us = 1800000000000000, .yes_person = 0u, .state = EDITORIAL_POST_STALE_STATE,
                                 .reason = EDITORIAL_STALE_EVENT_CHANGED, .approve_again = 1u};
    const yes_rows_facts draft = {.yes_us = 1800000000000000, .yes_person = YES_ROWS_TEST_PERSON,
                                  .state = EDITORIAL_POST_DRAFT, .reason = EDITORIAL_STALE_EVENT_CHANGED,
                                  .approval_why = POSTING_APPROVAL_EVENT_MOVED, .approve_again = 1u};
    const yes_rows_decision zero_decision = yes_rows_decide(&zero);
    const yes_rows_decision draft_decision = yes_rows_decide(&draft);
    yes_rows_test_expect(test, &zero_decision, YES_ROWS_NONE);
    yes_rows_test_expect(test, &draft_decision, YES_ROWS_NONE);
}

static void yes_rows_test_none_names_an_earlier_text(ctest_t *test) {
    const yes_rows_facts draft = {.state = EDITORIAL_POST_DRAFT, .earlier_out = 1u};
    const yes_rows_facts ended = {.yes_person = YES_ROWS_TEST_PERSON, .state = EDITORIAL_POST_REJECTED_STATE, .earlier_out = 1u};
    CHECK_EQ_U64(test, yes_rows_decide(&draft).yes, YES_ROWS_NONE);
    CHECK_EQ_STR(test, yes_rows_decide(&draft).why, "an earlier text of it may be online");
    CHECK_EQ_STR(test, yes_rows_decide(&ended).why, "the post was rejected after it");
}

CTEST_SUITE("yes_rows",
            {"none_names_an_earlier_text", yes_rows_test_none_names_an_earlier_text},
            {"null_facts", yes_rows_test_null_facts},
            {"every_state_and_reason", yes_rows_test_every_state_and_reason},
            {"stale_clauses", yes_rows_test_stale_clauses},
            {"rejected_and_withdrawn", yes_rows_test_rejected_and_withdrawn},
            {"approval_clauses", yes_rows_test_approval_clauses},
            {"none_has_no_clause", yes_rows_test_none_has_no_clause})
