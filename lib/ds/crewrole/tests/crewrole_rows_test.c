#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/crewrole/crewrole.h"

enum { GROUPS = 4, OUTSIDE = 3 };

static const uint32_t g_all_tools = CREWROLE_TOOLS_LOOK | CREWROLE_TOOLS_PROPOSE | CREWROLE_TOOLS_CHANGE | CREWROLE_TOOLS_HAND_IN;

static void check_result_and_box(ctest_t *test, const crewrole_row *row) {
    CHECK(test, row->writes >= CREWROLE_WRITES_NOTHING && row->writes <= CREWROLE_WRITES_DRAFTS);
    CHECK(test, row->box >= CREWROLE_BOX_READING && row->box <= CREWROLE_BOX_CLOSED);
    CHECK(test, row->given >= CREWROLE_GIVEN_REQUEST && row->given <= CREWROLE_GIVEN_QUESTION);
    CHECK(test, row->result >= CREWROLE_RESULT_ANALYSIS && row->result <= CREWROLE_RESULT_CARDS);
}

static void check_limits(ctest_t *test, const crewrole_row *row) {
    CHECK(test, row->steps_most > 0);
    CHECK(test, row->minutes_most > 0);
    CHECK(test, row->processes_most > 0);
    CHECK(test, row->work_bytes_most > 0);
}

static void check_agreement(ctest_t *test, const crewrole_row *row) {
    bool adds_papers = (row->tools & CREWROLE_TOOL_PAPER_ADD) != 0;
    bool answers = (row->tools & CREWROLE_TOOL_TALK_ANSWER) != 0;
    CHECK(test, adds_papers == (row->paper != CREWROLE_PAPER_NONE));
    CHECK(test, answers == (row->result == CREWROLE_RESULT_CARDS));
    CHECK(test, (row->writes == CREWROLE_WRITES_FOLDERS) == (row->box == CREWROLE_BOX_BUILDING));
    CHECK(test, row->box != CREWROLE_BOX_CLOSED || row->writes == CREWROLE_WRITES_NOTHING);
    CHECK_EQ_U64(test, row->tools & ~g_all_tools, 0);
}

static void every_job_has_a_result_and_a_box(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        const crewrole_row *row = crewrole_at((crewrole_job)job);
        CHECK(test, row != NULL);
        if (row == NULL) return;
        CHECK_EQ_U64(test, row->job, job);
        check_result_and_box(test, row);
        check_limits(test, row);
        check_agreement(test, row);
    }
}

static void what_is_no_job_has_no_row(ctest_t *test) {
    static const uint32_t outside[OUTSIDE] = {0, CREWROLE_JOBS + 1, UINT32_MAX};
    for (uint32_t index = 0; index < OUTSIDE; index++) CHECK(test, crewrole_at((crewrole_job)outside[index]) == NULL);
}

static void each_job_hands_in_its_kind_of_paper(ctest_t *test) {
    static const crewrole_paper papers[CREWROLE_JOBS + 1] = {
        [CREWROLE_ANALYST] = CREWROLE_PAPER_ANALYSIS, [CREWROLE_DESIGNER] = CREWROLE_PAPER_DESIGN,
        [CREWROLE_CRITIC] = CREWROLE_PAPER_FINDINGS,  [CREWROLE_READER] = CREWROLE_PAPER_FINDINGS,
        [CREWROLE_INVESTIGATOR] = CREWROLE_PAPER_REPORT,
    };
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) CHECK_EQ_U64(test, crewrole_at((crewrole_job)job)->paper, papers[job]);
}

static void only_a_coder_and_an_investigator_write_code(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        bool writes_code = job == CREWROLE_CODER || job == CREWROLE_INVESTIGATOR;
        CHECK(test, (crewrole_at((crewrole_job)job)->writes == CREWROLE_WRITES_FOLDERS) == writes_code);
    }
}

static void only_an_analyst_and_a_designer_write_drafts(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        bool drafts = job == CREWROLE_ANALYST || job == CREWROLE_DESIGNER;
        CHECK(test, (crewrole_at((crewrole_job)job)->writes == CREWROLE_WRITES_DRAFTS) == drafts);
    }
}

static void an_answerer_may_call_nothing_that_changes(ctest_t *test) {
    const crewrole_row *row = crewrole_at(CREWROLE_ANSWERER);
    CHECK_EQ_U64(test, row->tools, CREWROLE_TOOLS_LOOK | CREWROLE_TOOLS_PROPOSE | CREWROLE_TOOL_TALK_ANSWER);
    CHECK_EQ_U64(test, row->tools & CREWROLE_TOOLS_CHANGE, 0);
}

static void an_answerer_is_short_and_sees_no_source(ctest_t *test) {
    const crewrole_row *row = crewrole_at(CREWROLE_ANSWERER);
    CHECK_EQ_U64(test, row->box, CREWROLE_BOX_CLOSED);
    CHECK_EQ_U64(test, row->writes, CREWROLE_WRITES_NOTHING);
    CHECK_EQ_U64(test, row->minutes_most, 5);
    CHECK_EQ_U64(test, row->steps_most, 20);
}

static void only_the_lead_may_change_the_order_of_work(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) {
        bool changes = (crewrole_at((crewrole_job)job)->tools & CREWROLE_TOOLS_CHANGE) != 0;
        CHECK(test, changes == (job == CREWROLE_LEAD));
    }
}

static void a_reader_cannot_look_up_the_reasons_of_the_author(ctest_t *test) {
    CHECK_EQ_U64(test, crewrole_at(CREWROLE_READER)->tools, CREWROLE_TOOL_PAPER_ADD);
}

static void a_clerk_sees_no_source_and_calls_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, crewrole_at(CREWROLE_CLERK)->box, CREWROLE_BOX_CLOSED);
    CHECK_EQ_U64(test, crewrole_at(CREWROLE_CLERK)->tools, 0);
}

static void no_run_is_simply_repeated(ctest_t *test) {
    for (uint32_t job = 1; job <= CREWROLE_JOBS; job++) CHECK(test, !crewrole_at((crewrole_job)job)->repeatable);
}

static void a_tool_stands_in_one_group(ctest_t *test) {
    static const uint32_t groups[GROUPS] = {CREWROLE_TOOLS_LOOK, CREWROLE_TOOLS_PROPOSE, CREWROLE_TOOLS_CHANGE, CREWROLE_TOOLS_HAND_IN};
    for (uint32_t tool = CREWROLE_TOOL_SEARCH; tool <= CREWROLE_TOOL_TALK_ANSWER; tool <<= 1) {
        uint32_t found = 0;
        for (uint32_t index = 0; index < GROUPS; index++) found += (groups[index] & tool) != 0 ? 1u : 0u;
        CHECK_EQ_U64(test, found, 1);
    }
}

CTEST_SUITE("crewrole_rows",
            {"every_job_has_a_result_and_a_box", every_job_has_a_result_and_a_box},
            {"what_is_no_job_has_no_row", what_is_no_job_has_no_row},
            {"each_job_hands_in_its_kind_of_paper", each_job_hands_in_its_kind_of_paper},
            {"only_a_coder_and_an_investigator_write_code", only_a_coder_and_an_investigator_write_code},
            {"only_an_analyst_and_a_designer_write_drafts", only_an_analyst_and_a_designer_write_drafts},
            {"an_answerer_may_call_nothing_that_changes", an_answerer_may_call_nothing_that_changes},
            {"an_answerer_is_short_and_sees_no_source", an_answerer_is_short_and_sees_no_source},
            {"only_the_lead_may_change_the_order_of_work", only_the_lead_may_change_the_order_of_work},
            {"a_reader_cannot_look_up_the_reasons_of_the_author", a_reader_cannot_look_up_the_reasons_of_the_author},
            {"a_clerk_sees_no_source_and_calls_nothing", a_clerk_sees_no_source_and_calls_nothing},
            {"no_run_is_simply_repeated", no_run_is_simply_repeated},
            {"a_tool_stands_in_one_group", a_tool_stands_in_one_group})
