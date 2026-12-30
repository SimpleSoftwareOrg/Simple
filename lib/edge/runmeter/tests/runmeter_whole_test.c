#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/runmeter/tests/runmeter_kit.h"

enum { TEST_ROOM = 4096 };

static char test_text[TEST_ROOM];
static char test_said[TEST_ROOM];
static core_buf_t test_input;
static core_buf_t test_output;

static core_str_t build_opencode_sample(void) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_start(&test_input);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    return core_buf_str(&test_input);
}

static core_str_t build_claude_with(const char *first_total, const char *second_total, bool has_result) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_claude_system(&test_input);
    runmeter_kit_claude_assistant(&test_input);
    if (has_result) runmeter_kit_claude_result(&test_input, first_total);
    if (second_total != NULL) runmeter_kit_claude_result(&test_input, second_total);
    return core_buf_str(&test_input);
}

static const char *read_text(const runmeter_run *run, core_str_t text) {
    bool read = core_buf_init(&test_output, test_said, sizeof test_said) && runmeter_kit_read(&test_output, run, text, text.len);
    return read ? core_buf_cstr(&test_output) : "not read";
}

static void check_opencode_end(ctest_t *test) {
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, (runmeter_past){0, 0});
    core_str_t sample = build_opencode_sample();
    core_str_t rest = sample;
    runmeter_amount amount;
    sample.len -= 1u;
    CHECK(test, core_buf_init(&test_output, test_said, sizeof test_said));
    CHECK(test, runmeter_begin(&runmeter_kit_meter, &opencode));
    CHECK(test, runmeter_kit_feed(&test_output, sample, sample.len));
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_ANSWER);
    CHECK_EQ_U64(test, amount.answer, 2);
    CHECK_EQ_U64(test, amount.amount, 250000);
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_WHOLE);
    CHECK_EQ_U64(test, amount.answer, (uint64_t)INT64_MAX);
    CHECK_EQ_U64(test, amount.amount, 750000);
    CHECK_EQ_U64(test, amount.basis, RUNMETER_TOLD);
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_OVER);
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_OVER);
    CHECK(test, !runmeter_feed(&runmeter_kit_meter, &rest, &amount));
}

static void check_claude_end(ctest_t *test) {
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 0});
    core_str_t sample = build_claude_with("0.0234567", NULL, true);
    core_str_t rest = sample;
    runmeter_amount amount;
    CHECK(test, core_buf_init(&test_output, test_said, sizeof test_said));
    CHECK(test, runmeter_begin(&runmeter_kit_meter, &claude));
    CHECK(test, runmeter_kit_feed(&test_output, sample, sample.len));
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_WHOLE);
    CHECK_EQ_U64(test, amount.answer, (uint64_t)INT64_MAX);
    CHECK_EQ_U64(test, amount.amount, 23457);
    CHECK_EQ_U64(test, amount.basis, RUNMETER_TOLD);
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_OVER);
    CHECK(test, !runmeter_feed(&runmeter_kit_meter, &rest, &amount));
}

static void the_whole_run_comes_before_the_end_of_the_seat(ctest_t *test) {
    check_opencode_end(test);
    check_claude_end(test);
}

static void late_answers_are_followed_by_the_whole_run(ctest_t *test) {
    runmeter_past none = {0, 0};
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    core_str_t first;
    core_str_t second;
    runmeter_amount amount;
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_start(&test_input);
    runmeter_kit_opencode_finish(&test_input, "0.5", &runmeter_kit_sample_use);
    first = core_buf_str(&test_input);
    runmeter_kit_opencode_finish(&test_input, "0.25", &runmeter_kit_sample_use);
    second = (core_str_t){test_text + first.len, core_buf_len(&test_input) - first.len};
    CHECK(test, core_buf_init(&test_output, test_said, sizeof test_said));
    CHECK(test, runmeter_begin(&runmeter_kit_meter, &opencode));
    CHECK(test, runmeter_kit_feed(&test_output, first, first.len));
    core_buf_put_str(&test_output, core_str_from_cstr("seat ended\n"));
    CHECK(test, runmeter_kit_feed(&test_output, second, second.len));
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_WHOLE);
    runmeter_kit_write_amount(&test_output, &amount);
    CHECK_EQ_STR(test, core_buf_cstr(&test_output), "1 500000 told\nseat ended\n2 250000 told\nwhole 750000 told\n");
}

static void without_a_total_nothing_is_said(ctest_t *test) {
    static const char *const bad_totals[] = {"0", "0.0", "\"0.5\"", "null", NULL};
    runmeter_past none = {0, 0};
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, none);
    CHECK_EQ_STR(test, read_text(&claude, build_claude_with(NULL, NULL, false)), "no whole\nseat ended\n");
    for (size_t index = 0u; index < sizeof bad_totals / sizeof bad_totals[0]; index++) {
        CHECK_EQ_STR(test, read_text(&claude, build_claude_with(bad_totals[index], NULL, true)), "no whole\nseat ended\n");
    }
}

static void an_older_session_is_taken_off(ctest_t *test) {
    runmeter_run under = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 20000});
    runmeter_run same = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 23457});
    runmeter_run over = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 30000});
    core_str_t sample = build_claude_with("0.0234567", NULL, true);
    CHECK_EQ_STR(test, read_text(&under, sample), "whole 3457 told\nseat ended\n");
    CHECK_EQ_STR(test, read_text(&same, sample), "no whole\nseat ended\n");
    CHECK_EQ_STR(test, read_text(&over, sample), "no whole\nseat ended\n");
}

static void the_last_total_counts(ctest_t *test) {
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 0});
    CHECK_EQ_STR(test, read_text(&claude, build_claude_with("0.0234567", "0.05", true)), "whole 50000 told\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_past_of(&runmeter_kit_meter).told, 50000);
}

static void a_later_0_does_not_wipe_the_total(ctest_t *test) {
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 0});
    CHECK_EQ_STR(test, read_text(&claude, build_claude_with("0.0234567", "0", true)), "whole 23457 told\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_past_of(&runmeter_kit_meter).told, 23457);
    CHECK_EQ_STR(test, read_text(&claude, build_claude_with("0.0234567", "null", true)), "whole 23457 told\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_past_of(&runmeter_kit_meter).told, 23457);
}

static void check_refused(ctest_t *test, const runmeter_run *run) {
    core_str_t sample = build_opencode_sample();
    core_str_t rest = sample;
    runmeter_amount amount = {1, 2, RUNMETER_TOLD};
    CHECK(test, !runmeter_begin(&runmeter_kit_meter, run));
    CHECK(test, !runmeter_feed(&runmeter_kit_meter, &rest, &amount));
    CHECK_EQ_U64(test, rest.len, sample.len);
    CHECK_EQ_U64(test, runmeter_finish(&runmeter_kit_meter, &amount), RUNMETER_OVER);
}

static void begin_refuses(ctest_t *test) {
    static const char long_model[RUNMETER_MODEL_MAX + 2] =
        "mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm";
    static const agentrow unknown_row = {.program = "other"};
    runmeter_past none = {0, 0};
    runmeter_run good = runmeter_kit_run(RUNMETER_KIT_OPENCODE, "", true, none);
    runmeter_run no_row = {NULL, {NULL, 0}, NULL, 0, none};
    runmeter_run bad_program = {&unknown_row, {NULL, 0}, NULL, 0, none};
    runmeter_run bad_model = runmeter_kit_run(RUNMETER_KIT_OPENCODE, long_model, false, none);
    runmeter_run null_prices = {agentrow_at(RUNMETER_KIT_OPENCODE), {NULL, 0}, NULL, 1, none};
    runmeter_run null_model = {agentrow_at(RUNMETER_KIT_OPENCODE), {NULL, 3}, NULL, 0, none};
    core_str_t rest = build_opencode_sample();
    runmeter_amount amount;
    CHECK(test, !runmeter_begin(NULL, &good));
    CHECK(test, !runmeter_feed(NULL, &rest, &amount));
    CHECK_EQ_U64(test, runmeter_finish(NULL, &amount), RUNMETER_OVER);
    check_refused(test, NULL);
    check_refused(test, &no_row);
    check_refused(test, &bad_program);
    check_refused(test, &bad_model);
    check_refused(test, &null_prices);
    check_refused(test, &null_model);
}

CTEST_SUITE(
    "runmeter_whole",
    {"the_whole_run_comes_before_the_end_of_the_seat", the_whole_run_comes_before_the_end_of_the_seat},
    {"late_answers_are_followed_by_the_whole_run", late_answers_are_followed_by_the_whole_run},
    {"without_a_total_nothing_is_said", without_a_total_nothing_is_said},
    {"an_older_session_is_taken_off", an_older_session_is_taken_off},
    {"the_last_total_counts", the_last_total_counts},
    {"a_later_0_does_not_wipe_the_total", a_later_0_does_not_wipe_the_total},
    {"begin_refuses", begin_refuses})
