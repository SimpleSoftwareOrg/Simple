#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/runmeter/tests/runmeter_kit.h"

enum { TEST_ROOM = 4096, TEST_INPUT = 16384 };

static char test_text[TEST_INPUT];
static char test_said[TEST_ROOM];
static char test_part[TEST_ROOM];
static core_buf_t test_input;
static core_buf_t test_output;
static core_buf_t test_first;

static core_str_t build_agy_sample(void) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_agy_init(&test_input, "model-g");
    runmeter_kit_agy_step(&test_input, "0", "DONE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "1", "DONE", NULL);
    runmeter_kit_agy_step(&test_input, "2", "ACTIVE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "3", "DONE", &runmeter_kit_one_fresh);
    runmeter_kit_agy_result(&test_input, &runmeter_kit_sample_use);
    return core_buf_str(&test_input);
}

static core_str_t build_opencode_sample(void) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_start(&test_input);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    return core_buf_str(&test_input);
}

static core_str_t build_mixed_sample(void) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    runmeter_kit_opencode_finish(&test_input, "0", &runmeter_kit_sample_use);
    return core_buf_str(&test_input);
}

static core_str_t build_claude_sample(void) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_claude_system(&test_input);
    runmeter_kit_claude_assistant(&test_input);
    runmeter_kit_claude_result(&test_input, "0.0234567");
    return core_buf_str(&test_input);
}

static const char *read_text(const runmeter_run *run, core_str_t text, size_t piece) {
    bool read = core_buf_init(&test_output, test_said, sizeof test_said) && runmeter_kit_read(&test_output, run, text, piece);
    return read ? core_buf_cstr(&test_output) : "not read";
}

static void finish_into(void) {
    runmeter_amount amount;
    for (;;) {
        runmeter_end ended = runmeter_finish(&runmeter_kit_meter, &amount);
        if (ended == RUNMETER_ANSWER) {
            runmeter_kit_write_amount(&test_output, &amount);
        } else if (ended == RUNMETER_WHOLE) {
            runmeter_kit_write_amount(&test_output, &amount);
            core_buf_put_str(&test_output, core_str_from_cstr("seat ended\n"));
            return;
        } else {
            core_buf_put_str(&test_output, core_str_from_cstr("no whole\nseat ended\n"));
            return;
        }
    }
}

static void check_every_cut(ctest_t *test, const runmeter_run *run, core_str_t text, const char *wanted) {
    CHECK_EQ_STR(test, read_text(run, text, text.len), wanted);
    for (size_t piece = 1u; piece <= text.len; piece++) {
        CHECK_EQ_STR(test, read_text(run, text, piece), wanted);
    }
    for (size_t cut = 0u; cut <= text.len; cut++) {
        core_str_t left = {text.ptr, cut};
        core_str_t right = {text.ptr + cut, text.len - cut};
        CHECK(test, core_buf_init(&test_output, test_said, sizeof test_said));
        CHECK(test, runmeter_begin(&runmeter_kit_meter, run));
        CHECK(test, runmeter_kit_feed(&test_output, left, left.len == 0u ? 1u : left.len));
        CHECK(test, runmeter_kit_feed(&test_output, right, right.len == 0u ? 1u : right.len));
        finish_into();
        CHECK_EQ_STR(test, core_buf_cstr(&test_output), wanted);
    }
}

static void each_answer_is_one_record_and_counts_up(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run agy = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, none);
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    runmeter_run mixed = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "model-g", true, none);
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, none);
    check_every_cut(test, &agy, build_agy_sample(), "1 1710 worked-out\n2 3 worked-out\nno whole\nseat ended\n");
    check_every_cut(test, &opencode, build_opencode_sample(), "1 500000 told\n2 250000 told\nwhole 750000 told\nseat ended\n");
    check_every_cut(test, &mixed, build_mixed_sample(), "1 500000 told\n2 2085 worked-out\nno whole\nseat ended\n");
    check_every_cut(test, &claude, build_claude_sample(), "whole 23457 told\nseat ended\n");
}

static void check_restart(ctest_t *test, const runmeter_run *run, core_str_t text, const char *wanted) {
    for (size_t cut = 0u; cut <= text.len; cut++) {
        core_str_t head = {text.ptr, cut};
        CHECK(test, core_buf_init(&test_first, test_part, sizeof test_part));
        CHECK(test, runmeter_begin(&runmeter_kit_meter, run));
        CHECK(test, runmeter_kit_feed(&test_first, head, head.len == 0u ? 1u : head.len));
        CHECK(test, core_str_starts_with(core_str_from_cstr(wanted), core_buf_str(&test_first)));
        CHECK_EQ_STR(test, read_text(run, text, text.len), wanted);
    }
}

static void a_restart_gives_the_same_numbers(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run agy = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, none);
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    runmeter_run mixed = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "model-g", true, none);
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, none);
    check_restart(test, &agy, build_agy_sample(), "1 1710 worked-out\n2 3 worked-out\nno whole\nseat ended\n");
    check_restart(test, &opencode, build_opencode_sample(), "1 500000 told\n2 250000 told\nwhole 750000 told\nseat ended\n");
    check_restart(test, &mixed, build_mixed_sample(), "1 500000 told\n2 2085 worked-out\nno whole\nseat ended\n");
    check_restart(test, &claude, build_claude_sample(), "whole 23457 told\nseat ended\n");
}

static void an_answer_without_a_price_is_not_free(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run unpriced = runmeter_kit_run(RUNMETER_KIT_AGY, "", false, none);
    runmeter_run partial = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, none);
    core_str_t sample = build_agy_sample();
    const char *said = read_text(&unpriced, sample, sample.len);
    CHECK_EQ_STR(test, said, "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 2);
    CHECK_EQ_U64(test, core_str_find(core_str_from_cstr(said), core_str_from_cstr(" 0 ")), CORE_NPOS);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_agy_init(&test_input, "model-c");
    runmeter_kit_agy_step(&test_input, "0", "DONE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "3", "DONE", &runmeter_kit_one_fresh);
    said = read_text(&partial, core_buf_str(&test_input), core_buf_len(&test_input));
    CHECK_EQ_STR(test, said, "1 3 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
    CHECK_EQ_U64(test, core_str_find(core_str_from_cstr(said), core_str_from_cstr(" 0 ")), CORE_NPOS);
}

static void a_told_0_is_not_a_price(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run priced = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "model-g", true, none);
    runmeter_run unpriced = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "model-g", false, none);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, "0", &runmeter_kit_sample_use);
    CHECK_EQ_STR(test, read_text(&priced, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 2085 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 0);
    CHECK_EQ_STR(test, read_text(&unpriced, core_buf_str(&test_input), core_buf_len(&test_input)), "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
}

static void a_free_model_costs_0(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run free_run = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "model-free", true, none);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, "0", &runmeter_kit_sample_use);
    CHECK_EQ_STR(test, read_text(&free_run, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 0 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 0);
}

static void unknown_answers_leave_no_gap(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run unpriced = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", false, none);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    for (uint32_t count = 0u; count < 70u; count++) {
        runmeter_kit_opencode_finish(&test_input, "0", &runmeter_kit_sample_use);
    }
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    CHECK(test, !core_buf_overflow(&test_input));
    CHECK_EQ_STR(test, read_text(&unpriced, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 500000 told\n2 250000 told\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 70);
}

static void a_token_that_is_no_number_is_not_known(ctest_t *test) {
    static const char *const bad_fresh[] = {"1.5", "-1", "\"70\"", "null", NULL};
    runmeter_past none = {0, 0};
    runmeter_run agy = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, none);
    for (size_t index = 0u; index < sizeof bad_fresh / sizeof bad_fresh[0]; index++) {
        runmeter_kit_use bad = {bad_fresh[index], "500", "0", "90", "25"};
        (void)core_buf_init(&test_input, test_text, sizeof test_text);
        runmeter_kit_agy_init(&test_input, "model-g");
        runmeter_kit_agy_step(&test_input, "0", "DONE", &bad);
        runmeter_kit_agy_step(&test_input, "3", "DONE", &runmeter_kit_one_fresh);
        CHECK_EQ_STR(test, read_text(&agy, core_buf_str(&test_input), core_buf_len(&test_input)),
                     "1 3 worked-out\nno whole\nseat ended\n");
        CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
    }
}

static void a_step_is_counted_once(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run agy = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, none);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_agy_init(&test_input, "model-g");
    runmeter_kit_agy_step(&test_input, "0", "DONE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "0", "DONE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "3", "DONE", &runmeter_kit_one_fresh);
    CHECK_EQ_STR(test, read_text(&agy, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 1710 worked-out\n2 3 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 0);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_agy_init(&test_input, "model-g");
    runmeter_kit_agy_step(&test_input, "0.5", "DONE", &runmeter_kit_sample_use);
    runmeter_kit_agy_step(&test_input, "3", "DONE", &runmeter_kit_one_fresh);
    CHECK_EQ_STR(test, read_text(&agy, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 3 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
}

static void an_older_session_is_not_counted_again(ctest_t *test) {
    runmeter_past older = {1, 0};
    runmeter_run agy = runmeter_kit_run(RUNMETER_KIT_AGY, "", true, older);
    core_str_t sample = build_agy_sample();
    CHECK_EQ_STR(test, read_text(&agy, sample, sample.len), "1 3 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 0);
    CHECK_EQ_U64(test, runmeter_past_of(&runmeter_kit_meter).steps, 4);
}

static void a_broken_line_is_counted_and_passed_over(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    core_buf_put_str(&test_input, core_str_from_cstr("{\"type\":\n"));
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    CHECK_EQ_STR(test, read_text(&opencode, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 500000 told\n2 250000 told\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.broken, 1);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    core_buf_put_str(&test_input, core_str_from_cstr("\n"));
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    core_buf_put_str(&test_input, core_str_from_cstr("\n"));
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    CHECK_EQ_STR(test, read_text(&opencode, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 500000 told\n2 250000 told\nwhole 750000 told\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.broken, 0);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    core_buf_put_str(&test_input, core_str_from_cstr("{\"type\":\"step_finish\",\"part\":{\"cost\":0.5,\"cost\":0.5}}\n"));
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    CHECK_EQ_STR(test, read_text(&opencode, core_buf_str(&test_input), core_buf_len(&test_input)),
                 "1 250000 told\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.broken, 1);
}

static void the_last_line_needs_no_line_break(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    core_str_t sample = build_opencode_sample();
    sample.len -= 1u;
    CHECK_EQ_STR(test, read_text(&opencode, sample, sample.len), "1 500000 told\n2 250000 told\nwhole 750000 told\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.broken, 0);
    sample.len -= 4u;
    CHECK_EQ_STR(test, read_text(&opencode, sample, sample.len), "1 500000 told\nno whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.broken, 1);
}

CTEST_SUITE(
    "runmeter_answer",
    {"each_answer_is_one_record_and_counts_up", each_answer_is_one_record_and_counts_up},
    {"a_restart_gives_the_same_numbers", a_restart_gives_the_same_numbers},
    {"an_answer_without_a_price_is_not_free", an_answer_without_a_price_is_not_free},
    {"a_told_0_is_not_a_price", a_told_0_is_not_a_price},
    {"a_free_model_costs_0", a_free_model_costs_0},
    {"unknown_answers_leave_no_gap", unknown_answers_leave_no_gap},
    {"a_token_that_is_no_number_is_not_known", a_token_that_is_no_number_is_not_known},
    {"a_step_is_counted_once", a_step_is_counted_once},
    {"an_older_session_is_not_counted_again", an_older_session_is_not_counted_again},
    {"a_broken_line_is_counted_and_passed_over", a_broken_line_is_counted_and_passed_over},
    {"the_last_line_needs_no_line_break", the_last_line_needs_no_line_break})
