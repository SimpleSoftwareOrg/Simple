#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { SECOND = 2 };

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

typedef struct start_case {
    const char *args;
    run_start_asked want;
} start_case;

static run_issues_book first_list;
static run_lists_table lists;
static const char not_object[] = "the arguments must be a JSON object";
static const char issue_wrong[] = "issue must be an integer from 1 to 99999999";
static const char minutes_wrong[] = "minutes must be an integer from 1 to 60";
static const char steps_wrong[] = "steps must be an integer from 1 to 500";
static const char project_wrong[] = "project must be the name of a project or its number, from 1 to 999; leave it out for project 1";
static const char run_wrong[] = "run must be a run number, a positive integer; leave it out for the newest run";
static const char named_wrong[] = "run must be a run number, a positive integer";
static const char run_missing[] = "run is required: the number of the run, as in runs";
static const char no_arguments[] = "unknown argument; this tool takes no arguments";
static const char note_empty[] = "note says nothing: say what is wrong with the patch";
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
    {RUN_TOOLS_START, "{\"issue\":576,\"run\":1}", "unknown argument; the arguments are issue, project, minutes and steps"},
    {RUN_TOOLS_START, "{\"issue\":576,\"steps\":0}", steps_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"steps\":501}", steps_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"steps\":\"9\"}", steps_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"project\":0}", project_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"project\":1000}", project_wrong},
    {RUN_TOOLS_START, "{\"issue\":576,\"project\":\"two\"}", "there is no such project"},
    {RUN_TOOLS_START, "[576]", not_object},
    {RUN_TOOLS_STOP, "{\"run\":0}", run_wrong},
    {RUN_TOOLS_STOP, "{\"run\":-1}", run_wrong},
    {RUN_TOOLS_PUBLISH, "{\"run\":\"1\"}", named_wrong},
    {RUN_TOOLS_PUBLISH, "{}", run_missing},
    {RUN_TOOLS_PUBLISH, "", run_missing},
    {RUN_TOOLS_DISCARD, "{\"issue\":1}", only_run},
    {RUN_TOOLS_RETRY, "{\"run\":null}", run_wrong},
    {RUN_TOOLS_RUN, "{\"run\":9223372036854775808}", run_wrong},
    {RUN_TOOLS_ISSUES, "{\"label\":\"x\"}", "unknown argument; the only argument is project"},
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
    {RUN_TOOLS_AGAIN, "{}", run_missing},
    {RUN_TOOLS_AGAIN, "{\"note\":\"fix a.c:3\"}", run_missing},
    {RUN_TOOLS_AGAIN, "{\"run\":0,\"note\":\"fix\"}", named_wrong},
    {RUN_TOOLS_AGAIN, "{\"run\":7}", "note is required: say what is wrong with the patch"},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":5}", "note must be a text"},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":\"\"}", note_empty},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":\" \\n\\t\"}", note_empty},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":\"\\u200b\\u202e\"}", note_empty},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":\"fix\",\"part\":1}", "unknown argument; the arguments are run and note"},
    {RUN_TOOLS_AGAIN, "{\"run\":7,\"note\":\"fix\"}", "no such run"},
    {RUN_TOOLS_COUNT, "{}", "no such tool"},
};

static const order_case good_cases[] = {
    {RUN_TOOLS_STOP, "", {.verb = RUN_VERB_STOP}},
    {RUN_TOOLS_STOP, "{\"run\":1234}", {.run_id = 1234, .verb = RUN_VERB_STOP}},
    {RUN_TOOLS_PUBLISH, "{\"run\":7}", {.run_id = 7, .verb = RUN_VERB_PUBLISH}},
    {RUN_TOOLS_DISCARD, "{\"run\":9223372036854775807}", {.run_id = INT64_MAX, .verb = RUN_VERB_DISCARD}},
    {RUN_TOOLS_RETRY, "{\"run\":7}", {.run_id = 7, .verb = RUN_VERB_RETRY}},
};

static const start_case starts[] = {
    {"{\"issue\":576}", {.issue = 576}},
    {"{\"issue\":576,\"project\":1}", {.issue = 576}},
    {"{\"minutes\":60,\"issue\":99999999}", {.issue = 99999999, .wall_limit_ms = RUN_ASKED_WALL_MAX_MS, .given = RUN_GIVEN_WALL}},
    {"{\"issue\":576,\"steps\":1}", {.issue = 576, .steps = 1, .given = RUN_GIVEN_STEPS}},
    {"{\"issue\":576,\"steps\":500,\"minutes\":1}", {.issue = 576, .wall_limit_ms = RUN_MINUTE_MS, .steps = RUN_STEPS_MAX, .given = RUN_GIVEN_ALL}},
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

static void t_a_start_carries_only_the_limits_given(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof starts / sizeof starts[0]; index++) {
        run_start_asked want = starts[index].want;
        run_start_asked start = {.call_seq = 0};
        CHECK(test, run_tools_bench_open(false));
        want.source = RUN_SOURCE_TOOL;
        want.call_seq = run_tools_bench_seq();
        CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, index, starts[index].args), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
        CHECK(test, run_tools_bench_started(&start));
        CHECK_EQ_MEM(test, &start, sizeof start, &want, sizeof want);
        CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, want.call_seq);
    }
}

static void t_the_issues_of_another_project_are_asked_for(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false) && run_tools_bench_project(SECOND, "Kettle", "someone/kettle"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{\"project\":\"Kettle\"}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "project 2 (someone/kettle): the issues are not read yet\nrefreshing, ask again"));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_LIST_ASKED), 1);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_ASKED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{\"project\":\"Kettle\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_LIST_ASKED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{\"project\":\"Cup\"}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, "there is no such project; the projects are: Kettle (2)"));
}

static void hold_list(run_issues_book *book, const char *rows) {
    memset(book, 0, sizeof *book);
    book->at_us = run_tools_bench_now() - RUN_TOOLS_BENCH_SECOND;
    book->count = 1;
    book->text_bytes = strlen(rows) & UINT32_MAX;
    memcpy(book->text, rows, book->text_bytes);
}

static void t_each_project_shows_its_own_issues(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    memset(&lists, 0, sizeof lists);
    hold_list(&first_list, "12\tOf the first\n");
    hold_list(&lists.slots[1].book, "12\tOf the second\n");
    lists.slots[1].project = SECOND;
    CHECK(test, run_tools_bench_issues(&first_list) && run_tools_bench_lists(&lists));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "1 open issue with the factory's label, read 1 s ago\nissue 12: Of the first"));
    CHECK(test, run_tools_bench_project(SECOND, "Kettle", "someone/kettle"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{\"project\":2}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "project 2 (someone/kettle): 1 open issue with the factory's label, read 1 s ago\nissue 12: Of the second"));
}

static void t_a_project_can_be_named(ctest_t *test) {
    run_project_asked asked = {.call_seq = 0};
    CHECK(test, run_tools_bench_open(false) && run_tools_bench_project(SECOND, "Kettle", "someone/kettle"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":12,\"project\":\"Kettle\"}"), EVTEST_OK);
    CHECK(test, run_tools_bench_named(&asked));
    CHECK_EQ_U64(test, asked.project, SECOND);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, SECOND, "{\"issue\":12,\"project\":3}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(SECOND, 1, "there is no such project; the projects are: Kettle (2)"));
}

static void t_hold_and_open_are_left_to_the_projects(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_HOLD, 1, "{\"project\":2}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_OPEN, 1, "{\"project\":2}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
}

static void t_a_start_in_another_project_names_it(ctest_t *test) {
    run_project_asked want = {.project = RUN_TOOLS_PROJECT_MAX, .issue = 12, .wall_limit_ms = RUN_MINUTE_MS, .steps = 2,
                              .given = RUN_GIVEN_ALL, .source = RUN_SOURCE_TOOL, .role = RUN_ROLE_BUILDING};
    run_project_asked asked = {.call_seq = 0};
    CHECK(test, run_tools_bench_open(false));
    want.call_seq = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":12,\"project\":999,\"minutes\":1,\"steps\":2}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, run_tools_bench_named(&asked));
    CHECK_EQ_MEM(test, &asked, sizeof asked, &want, sizeof want);
    CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, want.call_seq);
}

static void t_the_texts_know_of_more_than_one_run(ctest_t *test) {
    CHECK(test, strstr(run_tools_rows[RUN_TOOLS_START].description, "One run works at a time") == NULL);
    CHECK(test, strstr(run_tools_rows[RUN_TOOLS_START].description, "up to four when the factory is set so") != NULL);
    CHECK(test, strstr(run_tools_rows[RUN_TOOLS_START].schema,
                       "\"project\":{\"type\":[\"string\",\"integer\"],\"maxLength\":48,\"minimum\":1,\"maximum\":999,") != NULL);
    CHECK(test, strstr(run_tools_rows[RUN_TOOLS_STOP].schema, "While more than one run works, 'stop', 'discard' and 'retry' need it.") != NULL);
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
    CHECK_EQ_STR(test, run_tools_rows[RUN_TOOLS_AGAIN].name, "factory_again");
    CHECK_EQ_U64(test, run_tools_rows[RUN_TOOLS_AGAIN].annotations, 0);
    CHECK(test, strstr(run_tools_rows[RUN_TOOLS_RETRY].description, "To repair its patch, use action 'again'.") != NULL);
}

static void t_a_worker_gets_no_answer(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        for (uint16_t tool = 0; tool <= RUN_TOOLS_COUNT; tool++) {
            CHECK_EQ_I64(test, run_tools_bench_call_as(caller, tool, caller, core_str_from_cstr("{}")), EVTEST_OK);
            CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
        }
    }
}

CTEST_SUITE("run_tools_args",
            {"bad_arguments_are_refused_in_words", t_bad_arguments_are_refused_in_words},
            {"good_arguments_become_one_order", t_good_arguments_become_one_order},
            {"a_start_carries_only_the_limits_given", t_a_start_carries_only_the_limits_given},
            {"the_issues_of_another_project_are_asked_for", t_the_issues_of_another_project_are_asked_for},
            {"each_project_shows_its_own_issues", t_each_project_shows_its_own_issues},
            {"a_project_can_be_named", t_a_project_can_be_named},
            {"hold_and_open_are_left_to_the_projects", t_hold_and_open_are_left_to_the_projects},
            {"a_start_in_another_project_names_it", t_a_start_in_another_project_names_it},
            {"the_table_is_well_formed", t_the_table_is_well_formed},
            {"the_texts_know_of_more_than_one_run", t_the_texts_know_of_more_than_one_run},
            {"a_worker_gets_no_answer", t_a_worker_gets_no_answer})
