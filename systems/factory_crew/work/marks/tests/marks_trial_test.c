#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

typedef struct trial_batch {
    uint64_t first_item;
    uint32_t count;
    uint8_t job;
    uint8_t work_class;
    uint8_t reserved[2];
    const char *model;
} trial_batch;

static bool put_role(uint8_t job, uint8_t work_class, uint8_t rung, const char *model) {
    uint64_t made = 0;
    marks_bench_role_req req = {.person = MARKS_BENCH_OWNER, .caller = CREW_CALLER_PERSON, .job = job,
                                .work_class = work_class, .rung = rung, .program = CREW_CLAUDE_CODE,
                                .effort = CREW_EFFORT_HIGH, .vendor = CREW_ANTHROPIC, .model = model};
    return marks_bench_ask_role(&req, &made) == CREW_DONE;
}

static bool land_many(const trial_batch *batch) {
    for (uint32_t idx = 0; idx < batch->count; idx++) {
        if (!marks_bench_land_accepted(batch->first_item + idx, batch->job, batch->work_class, batch->model)) {
            return false;
        }
    }
    return true;
}

static marks_choice pick_for(uint8_t job, uint8_t work_class, uint64_t turn) {
    marks_pick pick = {.turn = turn, .now_us = marks_bench_now(), .job = job, .work_class = work_class};
    return marks_choose(marks_bench_book(), &pick);
}

static void check_job_first_day(ctest_t *test, uint8_t job) {
    for (uint64_t turn = 0; turn < 100; turn++) {
        marks_choice choice = pick_for(job, CREW_PLAIN, turn);
        CHECK(test, choice.found == 1 && choice.is_trial == 0 && choice.not_examined == 1);
        CHECK_EQ_MEM(test, choice.model, choice.model_bytes, "first", 5);
    }
}

static void t_the_first_day_has_no_figures(ctest_t *test) {
    CHECK(test, marks_bench_open());
    for (uint8_t job = CREW_JOB_ANALYST; job <= CREW_JOB_ANSWERER; job++) {
        CHECK(test, put_role(job, CREW_PLAIN, 0, "first"));
        CHECK(test, put_role(job, CREW_PLAIN, 1, "second"));
    }
    for (uint8_t job = CREW_JOB_ANALYST; job <= CREW_JOB_ANSWERER; job++) check_job_first_day(test, job);
    CHECK(test, pick_for(CREW_JOB_CODER, CREW_HARD, 9).found == 0);
}

static uint32_t count_hundred_trials(ctest_t *test) {
    uint32_t trials = 0;
    for (uint64_t turn = 0; turn < 100; turn++) {
        marks_choice choice = pick_for(CREW_JOB_CODER, CREW_PLAIN, turn);
        CHECK(test, choice.found == 1);
        trials += choice.is_trial;
        CHECK_EQ_U64(test, pick_for(CREW_JOB_CODER, CREW_HARD, turn).is_trial, 0);
    }
    return trials;
}

static void t_one_in_ten_until_thirty(ctest_t *test) {
    CHECK(test, marks_bench_open());
    CHECK(test, put_role(CREW_JOB_CODER, CREW_PLAIN, 0, "proven"));
    CHECK(test, put_role(CREW_JOB_CODER, CREW_PLAIN, 1, "fresh"));
    CHECK(test, put_role(CREW_JOB_CODER, CREW_HARD, 0, "proven"));
    CHECK(test, put_role(CREW_JOB_CODER, CREW_HARD, 1, "fresh"));
    CHECK(test, land_many(&(trial_batch){.first_item = 1, .count = 29, .job = CREW_JOB_CODER,
                                         .work_class = CREW_PLAIN, .model = "proven"}));
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, pick_for(CREW_JOB_CODER, CREW_PLAIN, 9).is_trial, 0);
    CHECK(test, land_many(&(trial_batch){.first_item = 30, .count = 1, .job = CREW_JOB_CODER,
                                         .work_class = CREW_PLAIN, .model = "proven"}));
    CHECK_EQ_U64(test, pick_for(CREW_JOB_CODER, CREW_PLAIN, 9).is_trial, 0);
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, count_hundred_trials(test), 10);
    CHECK_EQ_MEM(test, pick_for(CREW_JOB_CODER, CREW_PLAIN, 9).model,
                 pick_for(CREW_JOB_CODER, CREW_PLAIN, 9).model_bytes, "fresh", 5);
    CHECK(test, land_many(&(trial_batch){.first_item = 101, .count = 30, .job = CREW_JOB_CODER,
                                         .work_class = CREW_PLAIN, .model = "fresh"}));
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, count_hundred_trials(test), 0);
}

static bool open_with_two_roles(void) {
    return marks_bench_open() && put_role(CREW_JOB_CODER, CREW_PLAIN, 0, "proven") &&
           put_role(CREW_JOB_CODER, CREW_PLAIN, 1, "fresh");
}

static uint32_t trials_of_hundred(void) {
    uint32_t trials = 0;
    for (uint64_t turn = 0; turn < 100; turn++) trials += pick_for(CREW_JOB_CODER, CREW_PLAIN, turn).is_trial;
    return trials;
}

static uint32_t give_many(uint64_t first_item, uint32_t count, const char *model, bool gives_up) {
    uint32_t done = 0;
    for (uint32_t idx = 0; idx < count; idx++) {
        uint64_t run = marks_bench_give_seat(first_item + idx, CREW_JOB_CODER, CREW_PLAIN, model);
        bool holds = run != 0 && (!gives_up || marks_bench_end_seat(run, CREW_ENDED_DONE, CREW_ITEM_UP));
        done += holds ? 1u : 0u;
    }
    return done;
}

static void t_a_busy_model_is_proven(ctest_t *test) {
    trial_batch batch = {.first_item = 1, .count = 5, .job = CREW_JOB_CODER, .work_class = CREW_PLAIN,
                         .model = "proven"};
    CHECK(test, open_with_two_roles());
    for (uint32_t day = 0; day < 20; day++) {
        CHECK(test, land_many(&batch));
        batch.first_item += batch.count;
        marks_bench_pass_days(1);
    }
    CHECK_EQ_U64(test, trials_of_hundred(), 10);
    CHECK(test, marks_bench_folds_again());
}

static void t_a_gone_piece_closes_after_its_days(ctest_t *test) {
    trial_batch late = {.first_item = 1, .count = 30, .job = CREW_JOB_CODER, .work_class = CREW_PLAIN,
                        .model = "proven"};
    trial_batch early = late;
    early.first_item = 100;
    CHECK(test, open_with_two_roles());
    CHECK_EQ_U64(test, give_many(late.first_item, late.count, "proven", false), late.count);
    CHECK(test, land_many(&early));
    marks_bench_pass_us(1);
    CHECK(test, land_many(&late));
    CHECK_EQ_U64(test, give_many(500, SCOREBOOK_PIECES, "proven", false), SCOREBOOK_PIECES);
    marks_bench_pass_us(MARKS_BENCH_TRIAL_US - 1);
    CHECK_EQ_U64(test, trials_of_hundred(), 0);
    marks_bench_pass_us(1);
    CHECK_EQ_U64(test, trials_of_hundred(), 10);
    CHECK(test, marks_bench_folds_again());
}

static void t_a_piece_that_left_open_never_counts(ctest_t *test) {
    CHECK(test, open_with_two_roles());
    CHECK_EQ_U64(test, give_many(1, 200, "proven", false), 200);
    marks_bench_pass_days(30);
    CHECK_EQ_U64(test, trials_of_hundred(), 0);
    CHECK(test, marks_bench_folds_again());
}

static void t_a_failure_closes_at_once(ctest_t *test) {
    CHECK(test, open_with_two_roles());
    CHECK(test, land_many(&(trial_batch){.first_item = 1, .count = 30, .job = CREW_JOB_CODER,
                                         .work_class = CREW_PLAIN, .model = "proven"}));
    marks_bench_pass_days(15);
    CHECK_EQ_U64(test, give_many(500, 29, "fresh", true), 29);
    CHECK_EQ_U64(test, trials_of_hundred(), 10);
    CHECK_EQ_U64(test, give_many(600, SCOREBOOK_PIECES, "fresh", false), SCOREBOOK_PIECES);
    CHECK_EQ_U64(test, trials_of_hundred(), 10);
    CHECK_EQ_U64(test, give_many(700, 1, "fresh", true), 1);
    CHECK_EQ_U64(test, trials_of_hundred(), 0);
    CHECK_EQ_U64(test, give_many(800, SCOREBOOK_PIECES, "fresh", false), SCOREBOOK_PIECES);
    CHECK_EQ_U64(test, trials_of_hundred(), 0);
    CHECK(test, marks_bench_folds_again());
}

static void t_proven_at_second_rung_trials_first_rung(ctest_t *test) {
    marks_choice normal;
    marks_choice trial;
    CHECK(test, marks_bench_open());
    CHECK(test, put_role(CREW_JOB_READER, CREW_PLAIN, 0, "newbie"));
    CHECK(test, put_role(CREW_JOB_READER, CREW_PLAIN, 1, "veteran"));
    CHECK(test, land_many(&(trial_batch){.first_item = 1, .count = 30, .job = CREW_JOB_READER,
                                         .work_class = CREW_PLAIN, .model = "veteran"}));
    marks_bench_pass_days(15);
    normal = pick_for(CREW_JOB_READER, CREW_PLAIN, 0);
    trial = pick_for(CREW_JOB_READER, CREW_PLAIN, 9);
    CHECK_EQ_U64(test, normal.is_trial, 0);
    CHECK_EQ_MEM(test, normal.model, normal.model_bytes, "veteran", 7);
    CHECK_EQ_U64(test, trial.is_trial, 1);
    CHECK_EQ_MEM(test, trial.model, trial.model_bytes, "newbie", 6);
    CHECK(test, marks_bench_folds_again());
}

static void t_hard_never_trials_beside_proven(ctest_t *test) {
    CHECK(test, marks_bench_open());
    CHECK(test, put_role(CREW_JOB_CODER, CREW_HARD, 0, "proven"));
    CHECK(test, put_role(CREW_JOB_CODER, CREW_HARD, 1, "fresh"));
    CHECK(test, land_many(&(trial_batch){.first_item = 1, .count = 30, .job = CREW_JOB_CODER,
                                         .work_class = CREW_HARD, .model = "proven"}));
    marks_bench_pass_days(15);
    for (uint64_t turn = 0; turn < 20; turn++) {
        marks_choice choice = pick_for(CREW_JOB_CODER, CREW_HARD, turn);
        CHECK_EQ_U64(test, choice.found, 1);
        CHECK_EQ_U64(test, choice.is_trial, 0);
        CHECK_EQ_MEM(test, choice.model, choice.model_bytes, "proven", 6);
    }
    CHECK(test, marks_bench_folds_again());
}

CTEST_SUITE("marks_trial",
            {"the_first_day_has_no_figures", t_the_first_day_has_no_figures},
            {"one_in_ten_until_thirty", t_one_in_ten_until_thirty},
            {"a_busy_model_is_proven", t_a_busy_model_is_proven},
            {"a_gone_piece_closes_after_its_days", t_a_gone_piece_closes_after_its_days},
            {"a_piece_that_left_open_never_counts", t_a_piece_that_left_open_never_counts},
            {"a_failure_closes_at_once", t_a_failure_closes_at_once},
            {"proven_at_second_rung_trials_first_rung", t_proven_at_second_rung_trials_first_rung},
            {"hard_never_trials_beside_proven", t_hard_never_trials_beside_proven})
