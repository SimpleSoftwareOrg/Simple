#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void t_run_none_question_negative_retries_then_stops_cap(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    step.question_code = WORK_QID_NONE;
    step.max_repeats = 2;
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_STEP, WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_step_attempts(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_frame(2, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_STEP, WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), WORK_STOP_CAP_REACHED);
}

static evtest_rc bind_images(uint8_t images) {
    work_content_bound bound = {.image_count = images};
    run_bench_fill(bound.job_id, WORK_JOB_ID_BYTES, 1);
    return run_bench_step_raw(WORK_CONTENT_BOUND, &bound, sizeof bound);
}

static void t_a_second_try_without_its_image_stops_the_run(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_UPLOAD, 0, 10);
    memcpy(step.text_ref, "image_1", 7);
    step.question_code = WORK_QID_NONE;
    step.max_repeats = 2;
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, bind_images(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_TYPE));
    CHECK_EQ_I64(test, bind_images(0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_replied(WORK_QKIND_STEP, WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON));
    CHECK(test, !run_is_active(run_bench_state()));
}

CTEST_SUITE("run_none_retry",
            {"a_second_try_without_its_image_stops_the_run", t_a_second_try_without_its_image_stops_the_run},
            {"run_none_question_negative_retries_then_stops_cap",
             t_run_none_question_negative_retries_then_stops_cap})
