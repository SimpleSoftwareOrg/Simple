#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/runmeter/tests/runmeter_kit.h"

enum { TEST_ROOM = 4096 };

typedef struct dollar_case {
    const char *text;
    const char *wanted;
} dollar_case;

typedef struct use_case {
    const char *model;
    runmeter_kit_use use;
    const char *wanted;
} use_case;

static char test_text[TEST_ROOM];
static char test_said[TEST_ROOM];
static core_buf_t test_input;
static core_buf_t test_output;

static const char *read_claude(const char *total) {
    runmeter_run claude = runmeter_kit_run(RUNMETER_KIT_CLAUDE, "", true, (runmeter_past){0, 0});
    bool read;
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_claude_result(&test_input, total);
    read = core_buf_init(&test_output, test_said, sizeof test_said) &&
           runmeter_kit_read(&test_output, &claude, core_buf_str(&test_input), core_buf_len(&test_input));
    return read ? core_buf_cstr(&test_output) : "not read";
}

static const char *read_opencode_cost(const char *model, const char *cost, const runmeter_kit_use *use) {
    runmeter_run opencode = runmeter_kit_run(RUNMETER_KIT_OPENCODE, model, true, (runmeter_past){0, 0});
    bool read;
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    runmeter_kit_opencode_finish(&test_input, cost, use);
    read = core_buf_init(&test_output, test_said, sizeof test_said) &&
           runmeter_kit_read(&test_output, &opencode, core_buf_str(&test_input), core_buf_len(&test_input));
    return read ? core_buf_cstr(&test_output) : "not read";
}

static const char *read_opencode(const char *model, const runmeter_kit_use *use) {
    return read_opencode_cost(model, "0", use);
}

static void dollars_are_rounded_up(ctest_t *test) {
    static const dollar_case cases[] = {
        {"0.5", "whole 500000 told\nseat ended\n"},
        {"12", "whole 12000000 told\nseat ended\n"},
        {"1.5e2", "whole 150000000 told\nseat ended\n"},
        {"0.5E+1", "whole 5000000 told\nseat ended\n"},
        {"1e-7", "whole 1 told\nseat ended\n"},
        {"1e-99", "whole 1 told\nseat ended\n"},
        {"0.12345678901234567", "whole 123457 told\nseat ended\n"},
        {"0.00000000000000000000001", "whole 1 told\nseat ended\n"},
        {"9223372036854.7758051", "whole 9223372036854775806 told\nseat ended\n"},
        {"9223372036854.7758060", "whole 9223372036854775806 told\nseat ended\n"},
        {"9223372036854.775806", "whole 9223372036854775806 told\nseat ended\n"},
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_STR(test, read_claude(cases[index].text), cases[index].wanted);
    }
}

static void dollars_that_are_no_amount(ctest_t *test) {
    static const char *const bad[] = {
        "9223372036854.7758061", "9223372036854.77580601", "92233720368547.758061e-1",
        "9223372036854.775807", "18446744073709551616", "1e99", "1e100", "1e-100", "-1", "-0.0",
    };
    for (size_t index = 0u; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_STR(test, read_claude(bad[index]), "no whole\nseat ended\n");
    }
    CHECK_EQ_STR(test, read_opencode_cost("", "9223372036854.7758061", &runmeter_kit_sample_use), "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
}

static void the_border_of_a_long_prompt(ctest_t *test) {
    static const use_case cases[] = {
        {"model-g", {"200000", "0", "0", "0", "0"}, "1 600000 worked-out\nno whole\nseat ended\n"},
        {"model-g", {"200001", "0", "0", "0", "0"}, "1 1200006 worked-out\nno whole\nseat ended\n"},
        {"model-g", {"199999", "1", "0", "0", "0"}, "1 599998 worked-out\nno whole\nseat ended\n"},
        {"model-g", {"199999", "1", "1", "0", "0"}, "1 1200003 worked-out\nno whole\nseat ended\n"},
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_STR(test, read_opencode(cases[index].model, &cases[index].use), cases[index].wanted);
    }
}

static void an_unknown_price_counts_only_when_used(ctest_t *test) {
    runmeter_kit_use without_read = {"70", "0", "0", "90", "25"};
    CHECK_EQ_STR(test, read_opencode("model-c", &without_read), "1 1935 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_STR(test, read_opencode("model-c", &runmeter_kit_sample_use), "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
}

static void sums_over_64_bits_are_not_known(ctest_t *test) {
    runmeter_kit_use fits = {"6148914691236", "0", "0", "0", "0"};
    runmeter_kit_use too_high = {"6148914691237", "0", "0", "0", "0"};
    runmeter_kit_use think_over = {"0", "0", "0", "18446744073709551615", "1"};
    CHECK_EQ_STR(test, read_opencode("model-c", &fits), "1 18446744073708 worked-out\nno whole\nseat ended\n");
    CHECK_EQ_STR(test, read_opencode("model-c", &too_high), "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
    CHECK_EQ_STR(test, read_opencode("model-c", &think_over), "no whole\nseat ended\n");
    CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
}

static void the_model_must_be_exact(ctest_t *test) {
    static const char *const names[] = {"model-", "model-gx", ""};
    for (size_t index = 0u; index < sizeof names / sizeof names[0]; index++) {
        CHECK_EQ_STR(test, read_opencode(names[index], &runmeter_kit_sample_use), "no whole\nseat ended\n");
        CHECK_EQ_U64(test, runmeter_kit_meter.unknown, 1);
    }
}

static void a_small_use_costs_1(ctest_t *test) {
    runmeter_kit_use small = {"0", "1", "0", "0", "0"};
    CHECK_EQ_STR(test, read_opencode("model-g", &small), "1 1 worked-out\nno whole\nseat ended\n");
}

CTEST_SUITE(
    "runmeter_money",
    {"dollars_are_rounded_up", dollars_are_rounded_up},
    {"dollars_that_are_no_amount", dollars_that_are_no_amount},
    {"the_border_of_a_long_prompt", the_border_of_a_long_prompt},
    {"an_unknown_price_counts_only_when_used", an_unknown_price_counts_only_when_used},
    {"sums_over_64_bits_are_not_known", sums_over_64_bits_are_not_known},
    {"the_model_must_be_exact", the_model_must_be_exact},
    {"a_small_use_costs_1", a_small_use_costs_1})
