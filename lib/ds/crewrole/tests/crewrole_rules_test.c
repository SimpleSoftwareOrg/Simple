#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/crewrole/crewrole.h"

enum { FAULTS = 5, UNKNOWN = 3, RUNS = 3 };

static void expect_rungs(ctest_t *test, crewrole_job job, crewrole_work work, const crewrole_start *expected) {
    for (uint32_t faults = 0; faults < FAULTS; faults++) CHECK_EQ_U64(test, crewrole_rung(job, work, faults), expected[faults]);
    CHECK_EQ_U64(test, crewrole_rung(job, work, UINT32_MAX), CREWROLE_ASK_PERSON);
}

static const crewrole_start g_plain[FAULTS] = {CREWROLE_RUNG_FIRST, CREWROLE_RUNG_FIRST, CREWROLE_RUNG_SECOND, CREWROLE_ASK_PERSON,
                                               CREWROLE_ASK_PERSON};
static const crewrole_start g_hard[FAULTS] = {CREWROLE_RUNG_SECOND, CREWROLE_RUNG_SECOND, CREWROLE_ASK_PERSON, CREWROLE_ASK_PERSON,
                                              CREWROLE_ASK_PERSON};
static const crewrole_start g_nobody[FAULTS] = {CREWROLE_ASK_PERSON, CREWROLE_ASK_PERSON, CREWROLE_ASK_PERSON, CREWROLE_ASK_PERSON,
                                                CREWROLE_ASK_PERSON};

static void the_second_fault_changes_the_rung(ctest_t *test) {
    expect_rungs(test, CREWROLE_CODER, CREWROLE_PLAIN, g_plain);
    expect_rungs(test, CREWROLE_CLERK, CREWROLE_PLAIN, g_plain);
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) expect_rungs(test, (crewrole_job)job, CREWROLE_HARD, g_hard);
}

static void a_job_that_is_always_hard_never_starts_on_the_first_rung(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        bool can_be_plain = job == CREWROLE_CODER || job == CREWROLE_CLERK;
        if (!can_be_plain) expect_rungs(test, (crewrole_job)job, CREWROLE_PLAIN, g_hard);
    }
}

static void an_unknown_class_counts_as_hard(ctest_t *test) {
    expect_rungs(test, CREWROLE_CODER, (crewrole_work)0, g_hard);
    expect_rungs(test, CREWROLE_CODER, (crewrole_work)(CREWROLE_HARD + 1), g_hard);
}

static void a_rung_for_no_job_is_a_question_to_a_person(ctest_t *test) {
    expect_rungs(test, (crewrole_job)0, CREWROLE_PLAIN, g_nobody);
    expect_rungs(test, (crewrole_job)(CREWROLE_JOBS + 1), CREWROLE_HARD, g_nobody);
}

static void only_a_coder_and_a_clerk_have_plain_work(ctest_t *test) {
    for (uint32_t job = 0; job <= CREWROLE_JOBS + 1; job++) {
        bool plain = job == CREWROLE_CODER || job == CREWROLE_CLERK;
        CHECK_EQ_U64(test, crewrole_class((crewrole_job)job, CREWROLE_RISK_USUAL), plain ? CREWROLE_PLAIN : CREWROLE_HARD);
        CHECK_EQ_U64(test, crewrole_class((crewrole_job)job, CREWROLE_RISK_HIGH), job == CREWROLE_CLERK ? CREWROLE_PLAIN : CREWROLE_HARD);
    }
}

static void unknown_risk_is_hard(ctest_t *test) {
    static const uint32_t unknown[UNKNOWN] = {CREWROLE_RISK_UNKNOWN, CREWROLE_RISK_HIGH + 1, UINT32_MAX};
    for (uint32_t index = 0; index < UNKNOWN; index++) {
        CHECK_EQ_U64(test, crewrole_class(CREWROLE_CODER, (crewrole_risk)unknown[index]), CREWROLE_HARD);
        CHECK_EQ_U64(test, crewrole_class(CREWROLE_CLERK, (crewrole_risk)unknown[index]), CREWROLE_PLAIN);
    }
}

static void r8_the_author_never_reads_its_own_work(ctest_t *test) {
    static const crewrole_run author = {.number = 7, .session = 5};
    static const crewrole_run same = {.number = 7, .session = 9};
    static const crewrole_run went_on = {.number = 8, .session = 5};
    static const crewrole_run other = {.number = 8, .session = 8};
    CHECK(test, !crewrole_may_read(&author, &author));
    CHECK(test, !crewrole_may_read(&same, &author));
    CHECK(test, !crewrole_may_read(&went_on, &author));
    CHECK(test, !crewrole_may_read(&author, &went_on));
    CHECK(test, crewrole_may_read(&other, &author));
}

static void an_unknown_run_or_session_may_not_read(ctest_t *test) {
    static const crewrole_run known = {.number = 9, .session = 9};
    static const crewrole_run unknown[RUNS] = {{0, 0}, {0, 3}, {3, 0}};
    for (uint32_t index = 0; index < RUNS; index++) {
        CHECK(test, !crewrole_may_read(&unknown[index], &known));
        CHECK(test, !crewrole_may_read(&known, &unknown[index]));
    }
}

CTEST_SUITE("crewrole_rules",
            {"the_second_fault_changes_the_rung", the_second_fault_changes_the_rung},
            {"a_job_that_is_always_hard_never_starts_on_the_first_rung", a_job_that_is_always_hard_never_starts_on_the_first_rung},
            {"an_unknown_class_counts_as_hard", an_unknown_class_counts_as_hard},
            {"a_rung_for_no_job_is_a_question_to_a_person", a_rung_for_no_job_is_a_question_to_a_person},
            {"only_a_coder_and_a_clerk_have_plain_work", only_a_coder_and_a_clerk_have_plain_work},
            {"unknown_risk_is_hard", unknown_risk_is_hard},
            {"r8_the_author_never_reads_its_own_work", r8_the_author_never_reads_its_own_work},
            {"an_unknown_run_or_session_may_not_read", an_unknown_run_or_session_may_not_read})
