#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

static const char *const r10_exam_row =
    "exam 1 digest=1111111111111111111111111111111111111111111111111111111111111111"
    " job=coder vendor=anthropic program=claude model=invented/coder-1 effort=high arm=none right=20 asked=30"
    " seconds=200 tokens=5000 price=9000";

static marks_bench_role_req base_req(uint64_t exam, uint8_t caller) {
    return (marks_bench_role_req){.person = MARKS_BENCH_OWNER, .exam = exam, .caller = caller, .job = CREW_JOB_CODER,
                                  .work_class = CREW_PLAIN, .rung = 0, .program = CREW_CLAUDE_CODE,
                                  .effort = CREW_EFFORT_HIGH, .vendor = CREW_ANTHROPIC, .model = "invented/coder-1"};
}

static bool role_flag_is(uint64_t exam, uint8_t not_examined) {
    const marks_role *role = marks_role_of(marks_bench_book(), CREW_JOB_CODER, CREW_PLAIN, 0);
    marks_pick pick = {.job = CREW_JOB_CODER, .work_class = CREW_PLAIN, .now_us = marks_bench_now()};
    marks_choice choice = marks_choose(marks_bench_book(), &pick);
    if (role == NULL || role->exam != exam || role->not_examined != not_examined) return false;
    return choice.found == 1 && choice.not_examined == not_examined;
}

static void t_r10_an_exam_or_a_persons_word(ctest_t *test) {
    uint64_t exam_num = 0;
    uint64_t made = 0;
    marks_bench_role_req req;
    CHECK(test, marks_bench_open());
    req = base_req(0, CREW_CALLER_PROGRAM);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_NOT_AGREED);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_ROLE_SET), 0);
    CHECK(test, marks_role_of(marks_bench_book(), CREW_JOB_CODER, CREW_PLAIN, 0) == NULL);
    req = base_req(0, CREW_CALLER_PERSON);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_DONE);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_ROLE_SET), 1);
    CHECK(test, role_flag_is(0, 1));
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, r10_exam_row, &exam_num), CREW_DONE);
    req = base_req(exam_num, CREW_CALLER_PROGRAM);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_DONE);
    CHECK(test, role_flag_is(exam_num, 0));
    CHECK(test, marks_bench_folds_again());
}

static void t_r10_refuses_mismatch_and_stranger(ctest_t *test) {
    uint64_t exam_num = 0;
    uint64_t made = 0;
    marks_bench_role_req req;
    CHECK(test, marks_bench_open());
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, r10_exam_row, &exam_num), CREW_DONE);
    req = base_req(exam_num + 99, CREW_CALLER_PERSON);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_NOT_FOUND);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.person = MARKS_BENCH_STRANGER;
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_NOT_YOURS);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.job = CREW_JOB_READER;
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_BAD_VALUE);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.program = CREW_ANTIGRAVITY;
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_BAD_VALUE);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.vendor = CREW_GOOGLE;
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_BAD_VALUE);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.effort = CREW_EFFORT_LOW;
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_BAD_VALUE);
    req = base_req(exam_num, CREW_CALLER_PERSON);
    req.model = "invented/other";
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_BAD_VALUE);
    CHECK(test, marks_role_of(marks_bench_book(), CREW_JOB_CODER, CREW_PLAIN, 0) == NULL);
}

static void check_bad_name_folds(ctest_t *test, const crew_role_set *role) {
    CHECK(test, marks_bench_raw_role_set(role, "al ha"));
    CHECK_EQ_U64(test, marks_bench_book()->bad_roles, 2);
    CHECK(test, marks_bench_raw_exam_done(&(crew_exam_done){.asked = 1, .job = CREW_JOB_CODER,
                                                            .program = CREW_CLAUDE_CODE, .vendor = CREW_ANTHROPIC,
                                                            .model_bytes = 5}, "al ha"));
    CHECK_EQ_U64(test, marks_bench_book()->bad_exams, 1);
}

static void t_r10_bad_envelope_and_direct_fold(ctest_t *test) {
    uint64_t made = 0;
    crew_role_set forged = {.person = MARKS_BENCH_OWNER, .exam = 777, .job = CREW_JOB_CODER, .work_class = CREW_PLAIN,
                            .program = CREW_CLAUDE_CODE, .effort = CREW_EFFORT_HIGH, .vendor = CREW_ANTHROPIC,
                            .model_bytes = 5};
    crew_asked bad = {.person = MARKS_BENCH_OWNER, .what = CREW_ASK_ROLE, .caller = CREW_CALLER_PERSON,
                      .value = marks_bench_pack_role(&(marks_bench_role_req){
                                   .job = CREW_JOB_CODER, .work_class = CREW_PLAIN, .program = CREW_CLAUDE_CODE,
                                   .vendor = CREW_ANTHROPIC}) |
                               ((uint64_t)1u << 48u),
                      .text_bytes = 5};
    CHECK(test, marks_bench_open());
    CHECK_EQ_U64(test, marks_bench_ask_raw(&bad, (const unsigned char *)"alpha", 5, &made), CREW_BAD_VALUE);
    bad.value &= ((uint64_t)1u << 48u) - 1u;
    bad.second = 1;
    CHECK_EQ_U64(test, marks_bench_ask_raw(&bad, (const unsigned char *)"alpha", 5, &made), CREW_BAD_VALUE);
    bad.second = 0;
    bad.text_seal = 1;
    CHECK_EQ_U64(test, marks_bench_ask_raw(&bad, (const unsigned char *)"alpha", 5, &made), CREW_BAD_VALUE);
    CHECK(test, marks_bench_raw_role_set(&forged, "alpha"));
    CHECK_EQ_U64(test, marks_bench_book()->bad_roles, 1);
    CHECK(test, marks_role_of(marks_bench_book(), CREW_JOB_CODER, CREW_PLAIN, 0) == NULL);
    forged.exam = 0;
    check_bad_name_folds(test, &forged);
    CHECK(test, marks_bench_raw_role_set(&forged, "alpha"));
    CHECK_EQ_U64(test, marks_role_of(marks_bench_book(), CREW_JOB_CODER, CREW_PLAIN, 0)->not_examined, 1);
    CHECK(test, marks_bench_folds_again());
}

CTEST_SUITE("marks_r10",
            {"r10_an_exam_or_a_persons_word", t_r10_an_exam_or_a_persons_word},
            {"r10_refuses_mismatch_and_stranger", t_r10_refuses_mismatch_and_stranger},
            {"r10_bad_envelope_and_direct_fold", t_r10_bad_envelope_and_direct_fold})
