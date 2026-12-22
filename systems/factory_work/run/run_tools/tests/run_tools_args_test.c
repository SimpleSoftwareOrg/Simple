#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

typedef struct args_case {
    uint16_t tool;
    const char *args;
    const char *said;
} args_case;

typedef struct order_case {
    uint16_t tool;
    const char *args;
    run_asked want;
} order_case;

static const char not_object[] = "the arguments must be a JSON object";
static const char issue_wrong[] = "issue must be an integer from 1 to 99999999";
static const char minutes_wrong[] = "minutes must be an integer from 1 to 60";
static const char run_wrong[] = "run must be a run number, a positive integer; leave it out for the newest run";
static const char named_wrong[] = "run must be a run number, a positive integer";
static const char run_missing[] = "run is required: the number of the run, as in runs";
static const char no_arguments[] = "unknown argument; this tool takes no arguments";
static const char only_run[] = "unknown argument; the only argument is run";

static const args_case bad_cases[] = {
    {RUN_TOOLS_START, "{}", "issue is required"},
    {RUN_TOOLS_START, "", "issue is required"},
    {RUN_TOOLS_START, "{\"issue\":0}", issue_wrong},
    {RUN_TOOLS_START, "{\"issue\":100000000}", issue_wrong},
    {RUN_TOOLS_START, "{\"issue\":\"576\"}", issue_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"minutes\":0}", minutes_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"minutes\":61}", minutes_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"minutes\":1.5}", minutes_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"run\":1}", "unknown argument; the arguments are issue and minutes"},
    {RUN_TOOLS_START, "[576]", not_object},
    {RUN_TOOLS_STOP, "{\"run\":0}", run_wrong},
    {RUN_TOOLS_STOP, "{\"run\":-1}", run_wrong},
    {RUN_TOOLS_PUBLISH, "{\"run\":\"1\"}", named_wrong},
    {RUN_TOOLS_PUBLISH, "{}", run_missing},
    {RUN_TOOLS_PUBLISH, "", run_missing},
    {RUN_TOOLS_DISCARD, "{\"issue\":1}", only_run},
    {RUN_TOOLS_RETRY, "{\"run\":null}", run_wrong},
    {RUN_TOOLS_RUN, "{\"run\":9223372036854775808}", run_wrong},
    {RUN_TOOLS_ISSUES, "{\"label\":\"x\"}", no_arguments},
    {RUN_TOOLS_RUNS, "{\"run\":1}", no_arguments},
    {RUN_TOOLS_LOG, "nope", not_object},
    {RUN_TOOLS_LOG, "{\"lines\":9}", only_run},
    {RUN_TOOLS_LOG, "{\"run\":7}", "no such run"},
    {RUN_TOOLS_PATCH, "{\"run\":0}", named_wrong},
    {RUN_TOOLS_PATCH, "{\"run\":7,\"part\":0}", "part must be an integer from 1 to 1000"},
    {RUN_TOOLS_PATCH, "{\"offset\":1}", "unknown argument; the arguments are run and part"},
    {RUN_TOOLS_PATCH, "{}", run_missing},
    {RUN_TOOLS_PATCH, "{\"run\":7}", "no such run"},
    {RUN_TOOLS_SAID, "{}", run_missing},
    {RUN_TOOLS_SAID, "{\"run\":7,\"part\":1001}", "part must be an integer from 1 to 1000"},
    {RUN_TOOLS_SAID, "{\"lines\":1}", "unknown argument; the arguments are run and part"},
    {RUN_TOOLS_SAID, "{\"run\":7}", "no such run"},
    {RUN_TOOLS_COUNT, "{}", "no such tool"},
};

static const order_case good_cases[] = {
    {RUN_TOOLS_START, "{\"issue\":576}", {.issue = 576, .verb = RUN_VERB_START}},
    {RUN_TOOLS_START, "{\"minutes\":60,\"issue\":99999999}",
     {.issue = 99999999, .wall_limit_ms = RUN_ASKED_WALL_MAX_MS, .verb = RUN_VERB_START}},
    {RUN_TOOLS_STOP, "", {.verb = RUN_VERB_STOP}},
    {RUN_TOOLS_STOP, "{\"run\":1234}", {.run_id = 1234, .verb = RUN_VERB_STOP}},
    {RUN_TOOLS_PUBLISH, "{\"run\":7}", {.run_id = 7, .verb = RUN_VERB_PUBLISH}},
    {RUN_TOOLS_DISCARD, "{\"run\":9223372036854775807}", {.run_id = INT64_MAX, .verb = RUN_VERB_DISCARD}},
    {RUN_TOOLS_RETRY, "{\"run\":7}", {.run_id = 7, .verb = RUN_VERB_RETRY}},
};

static void t_bad_arguments_are_refused_in_words(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    for (uint32_t index = 0; index < sizeof bad_cases / sizeof bad_cases[0]; index++) {
        const args_case *bad = &bad_cases[index];
        CHECK_EQ_I64(test, run_tools_bench_call(bad->tool, index, bad->args), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
        CHECK(test, run_tools_bench_says(index, 1, bad->said));
        CHECK(test, run_tools_table.tool_count == RUN_TOOLS_COUNT);
    }
    CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, 0);
}

static void t_good_arguments_become_one_order(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof good_cases / sizeof good_cases[0]; index++) {
        run_asked want = good_cases[index].want;
        run_asked asked = {.call_seq = 0};
        CHECK(test, run_tools_bench_open(false));
        want.source = RUN_SOURCE_TOOL;
        want.call_seq = run_tools_bench_seq();
        CHECK_EQ_I64(test, run_tools_bench_call(good_cases[index].tool, index, good_cases[index].args), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
        CHECK(test, run_tools_bench_asked(&asked));
        CHECK(test, memcmp(&asked, &want, sizeof want) == 0);
    }
}

static void t_the_table_is_well_formed(ctest_t *test) {
    CHECK_EQ_U64(test, declare_table_check(&run_tools_table), DECLARE_FINE);
    CHECK_EQ_STR(test, run_tools_rows[RUN_TOOLS_ISSUES].name, "factory_issues");
    CHECK_EQ_STR(test, run_tools_rows[RUN_TOOLS_RETRY].name, "factory_retry");
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_ISSUES].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_RUNS].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_RUN].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_LOG].annotations, DECLARE_READ_ONLY);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_DISCARD].annotations, DECLARE_DESTRUCTIVE);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_START].annotations, 0);
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_PUBLISH].annotations, 0);
}

CTEST_SUITE("run_tools_args",
            {"bad_arguments_are_refused_in_words", t_bad_arguments_are_refused_in_words},
            {"good_arguments_become_one_order", t_good_arguments_become_one_order},
            {"the_table_is_well_formed", t_the_table_is_well_formed})
