#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

static void make_name(char *buf, uint32_t size, const char *prefix, uint32_t num) {
    (void)snprintf(buf, size, "%s-%u", prefix, num);
}

static uint32_t fill_models(uint32_t count, const char *prefix) {
    char name[32];
    uint32_t added = 0;
    for (uint32_t idx = 0; idx < count; idx++) {
        make_name(name, sizeof name, prefix, idx);
        if (marks_bench_give_seat(idx + 1u, CREW_JOB_CODER, CREW_PLAIN, name) != 0) added++;
    }
    return added;
}

static const char *const extra_exam_row =
    "exam 1 digest=ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    " job=coder vendor=anthropic program=claude model=alpha effort=low arm=none right=1 asked=1"
    " seconds=1 tokens=0 price=0";

static void t_models_and_cells_limit(ctest_t *test) {
    uint64_t made = 0;
    marks_bench_role_req req = {.person = MARKS_BENCH_OWNER, .caller = CREW_CALLER_PERSON, .job = CREW_JOB_CODER,
                                .work_class = CREW_PLAIN, .rung = 0, .program = CREW_CLAUDE_CODE,
                                .effort = CREW_EFFORT_LOW, .vendor = CREW_ANTHROPIC, .model = "mod-full"};
    CHECK(test, marks_bench_open());
    CHECK_EQ_U64(test, fill_models(MARKS_MODELS_MOST, "mod"), MARKS_MODELS_MOST);
    CHECK_EQ_U64(test, marks_bench_book()->dropped_models, 0);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_FULL);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_ROLE_SET), 0);
    CHECK(test, marks_bench_give_seat(1000, CREW_JOB_CODER, CREW_PLAIN, "mod-extra") != 0);
    CHECK_EQ_U64(test, marks_bench_book()->dropped_models, 1);
    CHECK(test, marks_bench_open());
    CHECK(test, marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "shared") != 0);
    CHECK(test, marks_bench_give_seat(2, CREW_JOB_READER, CREW_PLAIN, "shared") != 0);
    CHECK_EQ_U64(test, fill_models(MARKS_CELLS_MOST - 2u, "cell"), MARKS_CELLS_MOST - 2u);
    CHECK_EQ_U64(test, marks_bench_book()->dropped_cells, 0);
    CHECK(test, marks_bench_give_seat(500, CREW_JOB_CLERK, CREW_PLAIN, "shared") != 0);
    CHECK_EQ_U64(test, marks_bench_book()->dropped_cells, 1);
}

static void fill_exams_and_roles(ctest_t *test) {
    crew_exam_done exam = {.asked = 1, .right = 1, .job = CREW_JOB_CODER, .program = CREW_CLAUDE_CODE,
                           .vendor = CREW_ANTHROPIC, .model_bytes = 5};
    crew_role_set role = {.person = MARKS_BENCH_OWNER, .job = CREW_JOB_CODER, .work_class = CREW_PLAIN,
                          .program = CREW_CLAUDE_CODE, .vendor = CREW_ANTHROPIC, .model_bytes = 5};
    for (uint32_t idx = 0; idx < MARKS_EXAMS_MOST; idx++) {
        exam.exam_digest[0] = idx & UINT8_MAX;
        CHECK(test, marks_bench_raw_exam_done(&exam, "alpha"));
    }
    CHECK_EQ_U64(test, marks_bench_book()->dropped_exams, 0);
    exam.exam_digest[0] = 200;
    CHECK(test, marks_bench_raw_exam_done(&exam, "alpha"));
    CHECK_EQ_U64(test, marks_bench_book()->dropped_exams, 1);
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        role.job = (1u + idx % CREW_JOB_ANSWERER) & UINT8_MAX;
        role.work_class = (1u + (idx / CREW_JOB_ANSWERER) % 2u) & UINT8_MAX;
        role.rung = (idx / (CREW_JOB_ANSWERER * 2u)) & UINT8_MAX;
        CHECK(test, marks_bench_raw_role_set(&role, "alpha"));
    }
    CHECK_EQ_U64(test, marks_bench_book()->dropped_roles, 0);
}

static void t_exams_and_roles_limit(ctest_t *test) {
    uint64_t made = 0;
    marks_bench_role_req req = {.person = MARKS_BENCH_OWNER, .caller = CREW_CALLER_PERSON, .job = CREW_JOB_ANSWERER,
                                .work_class = CREW_HARD, .rung = CREW_RUNG_MOST, .program = CREW_CLAUDE_CODE,
                                .effort = CREW_EFFORT_LOW, .vendor = CREW_ANTHROPIC, .model = "alpha"};
    crew_role_set extra_role = {.person = MARKS_BENCH_OWNER, .job = CREW_JOB_ANSWERER, .work_class = CREW_HARD,
                                .rung = CREW_RUNG_MOST, .program = CREW_CLAUDE_CODE, .vendor = CREW_ANTHROPIC,
                                .model_bytes = 5};
    CHECK(test, marks_bench_open());
    fill_exams_and_roles(test);
    CHECK_EQ_U64(test, marks_bench_ask_exam(MARKS_BENCH_OWNER, CREW_CALLER_PERSON, extra_exam_row, &made), CREW_FULL);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_EXAM_DONE), 0);
    CHECK_EQ_U64(test, marks_bench_ask_role(&req, &made), CREW_FULL);
    CHECK_EQ_U64(test, marks_bench_count(CREW_KIND_ROLE_SET), 0);
    CHECK(test, marks_bench_raw_role_set(&extra_role, "alpha"));
    CHECK_EQ_U64(test, marks_bench_book()->dropped_roles, 1);
    CHECK(test, marks_bench_folds_again());
}

static void t_factory_owners_limit(ctest_t *test) {
    static marks_book owners_book;
    for (uint32_t idx = 0; idx < MARKS_FACTORY_OWNERS; idx++) {
        owners_book.factory_owners[idx] = 10u + idx;
    }
    for (uint32_t idx = 0; idx < MARKS_FACTORY_OWNERS; idx++) {
        CHECK(test, marks_owns_factory(&owners_book, 10u + idx));
    }
    CHECK(test, !marks_owns_factory(&owners_book, 10u + MARKS_FACTORY_OWNERS));
    CHECK(test, !marks_owns_factory(&owners_book, 0));
}

static uint32_t give_range(uint32_t from, uint32_t until) {
    uint32_t added = 0;
    for (uint32_t idx = from; idx < until; idx++) {
        if (marks_bench_give_seat(idx + 1u, CREW_JOB_CODER, CREW_PLAIN, "alpha") != 0) added++;
    }
    return added;
}

static void t_late_cost_of_a_gone_piece(ctest_t *test) {
    uint64_t first_run;
    uint64_t reopened_run;
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    scorebook_sums sums;
    uint8_t both = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE;
    CHECK(test, marks_bench_open());
    first_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, 100, 10, both, {0}}));
    CHECK_EQ_U64(test, give_range(1, SCOREBOOK_PIECES + 1u), SCOREBOOK_PIECES);
    reopened_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, reopened_run != 0);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, 900, 90, both, {0}}));
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.price, 0);
    CHECK_EQ_U64(test, sums.share_ppm, 0);
    CHECK_EQ_U64(test, marks_find_run(marks_bench_book(), first_run)->price, 900);
    CHECK_EQ_U64(test, marks_find_run(marks_bench_book(), first_run)->share_ppm, 90);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){reopened_run, 1, 250, 25, both, {0}}));
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.price, 250);
    CHECK_EQ_U64(test, sums.share_ppm, 25);
}

static bool judge_first_item(uint64_t run, uint8_t judge, uint8_t result) {
    return marks_bench_judge(&(crew_work_judged){.run = run, .item = 1, .judge = judge, .result = result});
}

static void t_late_words_about_a_gone_piece(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t first_run;
    uint64_t reopened_run;
    CHECK(test, marks_bench_open());
    first_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_LANDING, CREW_LANDED));
    CHECK_EQ_U64(test, give_range(1, SCOREBOOK_PIECES + 1u), SCOREBOOK_PIECES);
    reopened_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_end_seat(first_run, CREW_ENDED_DONE, CREW_ITEM_UP));
    CHECK_EQ_U64(test, marks_bench_book()->gone_pieces, 1);
    CHECK(test, judge_first_item(reopened_run, CREW_JUDGE_LANDING, CREW_LANDED));
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_RELEASE, CREW_UNDONE));
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_READER, CREW_SENT_BACK));
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_CHECKS, CREW_PASSED));
    CHECK_EQ_U64(test, marks_bench_book()->gone_pieces, 4);
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs + marks_bench_book()->bad_judgements, 0);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).hits, 1);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &key, SCOREBOOK_GREEN_AT_ONCE, marks_bench_now()).pieces, 0);
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), &key, marks_bench_now()).accepted, 1);
    CHECK(test, marks_bench_folds_again());
}

static uint32_t give_same_item(uint64_t item, uint32_t count) {
    uint32_t added = 0;
    for (uint32_t idx = 0; idx < count; idx++) {
        added += marks_bench_give_seat(item, CREW_JOB_CODER, CREW_PLAIN, "alpha") != 0 ? 1u : 0u;
    }
    return added;
}

static void t_runs_limit(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t first_run;
    uint64_t second_run;
    CHECK(test, marks_bench_open());
    first_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    second_run = marks_bench_give_seat(2, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_LANDING, CREW_LANDED));
    CHECK_EQ_U64(test, give_same_item(3, MARKS_RUNS_MOST - 2u), MARKS_RUNS_MOST - 2u);
    CHECK(test, marks_find_run(marks_bench_book(), first_run) != NULL);
    CHECK_EQ_U64(test, give_same_item(3, 1), 1);
    CHECK(test, marks_find_run(marks_bench_book(), first_run) == NULL);
    CHECK(test, marks_find_run(marks_bench_book(), second_run) != NULL);
    CHECK(test, judge_first_item(first_run, CREW_JUDGE_RELEASE, CREW_UNDONE));
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs, 1);
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), &key, marks_bench_now()).accepted, 1);
}

static void t_unknown_time_does_not_fail(ctest_t *test) {
    uint64_t run;
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_open());
    marks_bench_lose_time();
    run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, run != 0);
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = 1, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_LANDED}));
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), &key, 0).pieces, 1);
    CHECK_EQ_U64(test, marks_bench_book()->bad_judgements, 0);
    CHECK(test, marks_bench_folds_again());
}

CTEST_SUITE("marks_limits",
            {"models_and_cells_limit", t_models_and_cells_limit},
            {"exams_and_roles_limit", t_exams_and_roles_limit},
            {"factory_owners_limit", t_factory_owners_limit},
            {"late_cost_of_a_gone_piece", t_late_cost_of_a_gone_piece},
            {"late_words_about_a_gone_piece", t_late_words_about_a_gone_piece},
            {"runs_limit", t_runs_limit},
            {"unknown_time_does_not_fail", t_unknown_time_does_not_fail})
