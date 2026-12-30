#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

typedef struct whole_case {
    uint16_t tool;
    uint8_t phase;
    uint8_t is_error;
    uint8_t verdict;
    uint16_t work;
    const char *said;
} whole_case;

static const whole_case whole_cases[] = {
    {RUN_TOOLS_STOP, RUN_PHASE_RUNNING, 0, 0, RUN_CONTAINER_STOP, "run 1200: stop asked"},
    {RUN_TOOLS_STOP, RUN_PHASE_PREPARING, 0, 0, RUN_CONTAINER_STOP, "run 1200: stop asked"},
    {RUN_TOOLS_PUBLISH, RUN_PHASE_READY, 0, 0, RUN_PUBLISH_WANTED, "run 1200: publishing"},
    {RUN_TOOLS_PUBLISH, RUN_PHASE_READY, 1, RUN_PATCH_LINK, 0,
     "run 1200: ended with a refused patch, its patch is refused (a link): this is not possible now"},
    {RUN_TOOLS_PUBLISH, RUN_PHASE_PUBLISHED, 1, 0, 0, "run 1200 is published: this is not possible now"},
    {RUN_TOOLS_DISCARD, RUN_PHASE_FAILED, 0, 0, RUN_DISCARD_WANTED, "run 1200: discarding"},
    {RUN_TOOLS_DISCARD, RUN_PHASE_RUNNING, 1, 0, 0, "run 1200 is running: this is not possible now"},
    {RUN_TOOLS_RETRY, RUN_PHASE_HARVESTING, 1, 0, 0, "run 1200 is harvesting: this is not possible now"},
};

static run_ledger_book book;

static bool hold_run(uint8_t phase, uint8_t verdict) {
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = (run_ledger_row){.run_id = 1200, .issue = 576, .phase = phase, .verdict = verdict, .files = 1};
    return run_tools_bench_open(true) && run_tools_bench_rows(&book);
}

static const char *arguments_of(uint16_t tool) {
    return tool == RUN_TOOLS_PUBLISH ? "{\"run\":1200}" : "{}";
}

static void t_every_order_has_one_answer(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof whole_cases / sizeof whole_cases[0]; index++) {
        const whole_case *one = &whole_cases[index];
        CHECK(test, hold_run(one->phase, one->verdict));
        CHECK_EQ_I64(test, run_tools_bench_call(one->tool, index, arguments_of(one->tool)), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_count(RUN_CALL_REPLY), 1);
        CHECK(test, run_tools_bench_says(index, one->is_error, one->said));
        if (one->work != 0u) CHECK_EQ_U64(test, run_tools_bench_count(one->work), 1);
        CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, 0);
    }
}

static void t_a_start_names_its_run_and_the_next_is_busy(ctest_t *test) {
    uint64_t run_id;
    core_buf_t text;
    char want[128];
    CHECK(test, run_tools_bench_open(true));
    run_id = run_tools_bench_seq() + 1u;
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":576,\"minutes\":5}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "run ", run_id, " started for issue 576");
    CHECK(test, run_tools_bench_says(1, 0, want));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 1);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 2, "{\"issue\":577}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "busy: run ", run_id, " is working");
    run_tools_put_number(&text, "busy: only one run at a time is allowed now, and run ", run_id, " is at work");
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 0);
}

static void t_a_start_and_the_list_name_another_project(ctest_t *test) {
    uint64_t run_id;
    core_buf_t text;
    char want[128];
    CHECK(test, run_tools_bench_open(true));
    run_id = run_tools_bench_seq() + 1u;
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":12,\"project\":2}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "run ", run_id, " started for issue 12 of project 2");
    CHECK(test, run_tools_bench_says(1, 0, want));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 1);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUNS, 2, "{}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "run ", run_id, ": issue 12 of project 2, preparing, 0 s");
    CHECK(test, run_tools_bench_says(2, 0, want));
}

static void t_a_refused_start_does_not_name_the_project_behind_it(ctest_t *test) {
    CHECK(test, hold_run(RUN_PHASE_RUNNING, 0));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":12,\"project\":2}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, "busy: only one run at a time is allowed now, and run 1200 is at work"));
}

static void t_the_run_and_the_list_know_the_repository(ctest_t *test) {
    core_str_t said = {.ptr = NULL, .len = 0};
    CHECK(test, hold_run(RUN_PHASE_RUNNING, 0) && run_tools_bench_project(2, "Kettle", "someone/kettle"));
    book.rows[0].project = 2;
    CHECK(test, run_tools_bench_rows(&book));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_said(1, 0, &said));
    CHECK(test, core_str_find(said, core_str_from_cstr("project: 2 (someone/kettle)")) != CORE_NPOS);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUNS, 2, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_said(2, 0, &said));
    CHECK(test, core_str_find(said, core_str_from_cstr("issue 576 of project 2 (someone/kettle)")) != CORE_NPOS);
}

static void t_a_retry_has_a_new_number(ctest_t *test) {
    uint64_t run_id;
    core_buf_t text;
    char want[128];
    CHECK(test, hold_run(RUN_PHASE_DISCARDED, 0));
    run_id = run_tools_bench_seq() + 1u;
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RETRY, 1, "{\"run\":1200}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "run ", run_id, " started for issue 576");
    CHECK(test, run_tools_bench_says(1, 0, want));
}

static bool hold_two(uint8_t older, uint8_t newer) {
    bool open = hold_run(older, RUN_PATCH_GOOD);
    book.rows[1] = book.rows[0];
    book.rows[1].run_id = 1300;
    book.rows[1].phase = newer;
    book.used = 2;
    return open && run_tools_bench_rows(&book);
}

static void t_a_publish_without_a_run_is_refused(ctest_t *test) {
    CHECK(test, hold_two(RUN_PHASE_PUBLISHED, RUN_PHASE_READY));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, "run is required: the number of the run, as in runs"));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
}

static void t_the_named_run_is_published(ctest_t *test) {
    run_asked asked = {0};
    CHECK(test, hold_two(RUN_PHASE_READY, RUN_PHASE_READY));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_asked(&asked));
    CHECK_EQ_U64(test, asked.run_id, 1200);
    CHECK(test, run_tools_bench_says(1, 0, "run 1200: publishing"));
}

static void t_two_working_runs_need_a_name(ctest_t *test) {
    static const uint16_t tools[] = {RUN_TOOLS_STOP, RUN_TOOLS_DISCARD, RUN_TOOLS_RETRY};
    CHECK(test, hold_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING));
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK_EQ_I64(test, run_tools_bench_call(tools[index], index, "{}"), EVTEST_OK);
        CHECK(test, run_tools_bench_says(index, 1, "two runs are working: name the run"));
        CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    }
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, 5, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(5, 0, "run 1200: stop asked"));
}

static void t_the_last_free_place_goes_to_one_of_two_starts(ctest_t *test) {
    uint64_t run_id;
    core_buf_t text;
    char want[128];
    CHECK(test, hold_run(RUN_PHASE_RUNNING, 0));
    book.limit = 2;
    CHECK(test, run_tools_bench_rows(&book));
    run_id = run_tools_bench_seq() + 1u;
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 1, "{\"issue\":577}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 1);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_START, 2, "{\"issue\":578}"), EVTEST_OK);
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "busy: run ", run_id, " is working on issue 577, and no more runs start at once");
    CHECK(test, run_tools_bench_says(2, 1, want));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 0);
}

static bool busy_reads(run_answered answer, const char *want) {
    static char room[128];
    core_buf_t said;
    (void)core_buf_init(&said, room, sizeof room);
    run_tools_say_answer(&said, &answer, &(run_tools_row_view){.book = &book});
    return strcmp(core_buf_cstr(&said), want) == 0;
}

static void t_a_busy_answer_says_why_when_two_may_run(ctest_t *test) {
    run_answered answer = {.run_id = 1200, .issue = 7, .verb = RUN_VERB_START, .answer = RUN_ANSWER_BUSY};
    book = (run_ledger_book){.used = 1, .limit = 2};
    book.rows[0] = (run_ledger_row){.run_id = 1200, .issue = 7, .phase = RUN_PHASE_RUNNING};
    CHECK(test, busy_reads(answer, "busy: run 1200 is working on issue 7"));
    answer.issue = 8;
    CHECK(test, busy_reads(answer, "busy: run 1200 is working on issue 7, and no more runs start at once"));
    book.limit = 1;
    CHECK(test, busy_reads(answer, "busy: only one run at a time is allowed now, and run 1200 is at work"));
    answer.issue = 7;
    CHECK(test, busy_reads(answer, "busy: run 1200 is working"));
}

static void t_an_unknown_run_is_no_such_run(ctest_t *test) {
    static const uint16_t tools[] = {RUN_TOOLS_STOP, RUN_TOOLS_PUBLISH, RUN_TOOLS_DISCARD, RUN_TOOLS_RETRY};
    CHECK(test, run_tools_bench_open(true));
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK_EQ_I64(test, run_tools_bench_call(tools[index], index, "{\"run\":5}"), EVTEST_OK);
        CHECK(test, run_tools_bench_says(index, 1, "no such run"));
        if (tools[index] == RUN_TOOLS_PUBLISH) continue;
        CHECK_EQ_I64(test, run_tools_bench_call(tools[index], index, "{}"), EVTEST_OK);
        CHECK(test, run_tools_bench_says(index, 1, "no such run"));
    }
}

static void t_an_old_list_is_read_again_with_one_reply(ctest_t *test) {
    CHECK(test, run_tools_bench_open(true));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_CALL_REPLY), 1);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_ISSUES_WANTED), 1);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 2, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, run_tools_bench_says(2, 0, "the issues are not read yet\nrefreshing, ask again"));
}

CTEST_SUITE("run_tools_order",
            {"every_order_has_one_answer", t_every_order_has_one_answer},
            {"a_start_names_its_run_and_the_next_is_busy", t_a_start_names_its_run_and_the_next_is_busy},
            {"a_start_and_the_list_name_another_project", t_a_start_and_the_list_name_another_project},
            {"a_refused_start_does_not_name_the_project_behind_it", t_a_refused_start_does_not_name_the_project_behind_it},
            {"the_run_and_the_list_know_the_repository", t_the_run_and_the_list_know_the_repository},
            {"a_retry_has_a_new_number", t_a_retry_has_a_new_number},
            {"a_publish_without_a_run_is_refused", t_a_publish_without_a_run_is_refused},
            {"the_named_run_is_published", t_the_named_run_is_published},
            {"two_working_runs_need_a_name", t_two_working_runs_need_a_name},
            {"the_last_free_place_goes_to_one_of_two_starts", t_the_last_free_place_goes_to_one_of_two_starts},
            {"a_busy_answer_says_why_when_two_may_run", t_a_busy_answer_says_why_when_two_may_run},
            {"an_unknown_run_is_no_such_run", t_an_unknown_run_is_no_such_run},
            {"an_old_list_is_read_again_with_one_reply", t_an_old_list_is_read_again_with_one_reply})
