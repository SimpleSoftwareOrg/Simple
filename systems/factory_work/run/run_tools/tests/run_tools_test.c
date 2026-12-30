#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { NINTH = 8, LONG_LINE = 1000 };

static run_issues_book list;
static run_ledger_book book;
static run_view screen;

static run_answered taken(uint64_t call_seq, uint64_t run_id) {
    run_answered answer = {.call_seq = call_seq, .run_id = run_id, .verb = RUN_VERB_STOP, .source = RUN_SOURCE_TOOL,
                           .answer = RUN_ANSWER_TAKEN};
    return answer;
}

static uint32_t open_waits(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        if (run_tools_bench_waits()->open[index].call_seq != 0u) count++;
    }
    return count;
}

static void t_eight_calls_wait_and_the_ninth_is_refused(ctest_t *test) {
    uint64_t seqs[RUN_TOOLS_WAITS];
    run_answered answer;
    CHECK(test, run_tools_bench_open(false));
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        seqs[index] = run_tools_bench_seq();
        CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, index, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_count(RUN_ASKED), 1);
        CHECK_EQ_U64(test, run_tools_bench_count(RUN_CALL_REPLY), 0);
    }
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, NINTH, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, run_tools_bench_says(NINTH, 1, "busy, ask again"));
    answer = taken(seqs[5], 50);
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK(test, run_tools_bench_says(5, 0, "run 50: stop asked"));
    CHECK_EQ_U64(test, open_waits(), RUN_TOOLS_WAITS - 1);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, NINTH, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_ASKED), 1);
    CHECK_EQ_I64(test, run_tools_bench_refold(), EVTEST_OK);
    CHECK_EQ_U64(test, open_waits(), RUN_TOOLS_WAITS);
}

static void t_an_answer_finds_its_call_by_seq(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    run_answered answer;
    CHECK(test, run_tools_bench_open(false));
    first = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, 1, "{\"run\":10}"), EVTEST_OK);
    second = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, 2, "{\"run\":20}"), EVTEST_OK);
    answer = taken(second, 20);
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 0, "run 20: stop asked"));
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
    answer = taken(first, 10);
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "run 10: stop asked"));
}

static void t_answers_of_others_get_no_reply(ctest_t *test) {
    run_answered answer = taken(0, 10);
    uint64_t seq;
    CHECK(test, run_tools_bench_open(false));
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
    seq = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, 1, "{}"), EVTEST_OK);
    answer = taken(seq, 10);
    answer.source = RUN_SOURCE_SCREEN;
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 0);
}

static void t_a_restart_forgets_the_waits(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_STOP, index, "{}"), EVTEST_OK);
    }
    CHECK_EQ_U64(test, open_waits(), RUN_TOOLS_WAITS);
    CHECK_EQ_I64(test, run_tools_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, open_waits(), 0);
}

static void t_a_fresh_list_is_answered_without_an_order(ctest_t *test) {
    static const char rows[] = "576\tREADME claims\n";
    CHECK(test, run_tools_bench_open(false));
    memset(&list, 0, sizeof list);
    list.at_us = run_tools_bench_now() - 12ll * RUN_TOOLS_BENCH_SECOND;
    list.count = 1;
    list.text_bytes = sizeof rows - 1u;
    memcpy(list.text, rows, sizeof rows - 1u);
    CHECK(test, run_tools_bench_issues(&list));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, run_tools_bench_says(1, 0, "1 open issue with the factory's label, read 12 s ago\nissue 576: README claims"));
}

static void t_an_empty_list_is_asked_for_once(ctest_t *test) {
    run_asked asked = {.call_seq = 0};
    uint64_t seq;
    CHECK(test, run_tools_bench_open(false));
    seq = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "the issues are not read yet\nrefreshing, ask again"));
    CHECK(test, run_tools_bench_asked(&asked));
    CHECK_EQ_U64(test, asked.verb, RUN_VERB_ISSUES);
    CHECK_EQ_U64(test, asked.source, RUN_SOURCE_TOOL);
    CHECK_EQ_U64(test, asked.call_seq, seq);
    CHECK_EQ_U64(test, open_waits(), 0);
    memset(&list, 0, sizeof list);
    list.asking = 1;
    CHECK(test, run_tools_bench_open(false));
    CHECK(test, run_tools_bench_issues(&list));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_ISSUES, 1, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
}

static void t_runs_are_read_from_the_ledger(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUNS, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "no runs"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, "no such run"));
    memset(&book, 0, sizeof book);
    book.used = 2;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_HARVESTING};
    book.rows[1] = (run_ledger_row){.run_id = 20, .issue = 2, .phase = RUN_PHASE_PREPARING};
    CHECK(test, run_tools_bench_rows(&book));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUNS, 2, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 0, "run 20: issue 2, preparing, 0 s\nrun 10: issue 1, harvesting, 0 s"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 3, "{\"run\":30}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(3, 1, "no such run"));
}

static bool shows(uint32_t which, const char *part) {
    core_str_t said = {.ptr = NULL, .len = 0};
    return run_tools_bench_said(which, 0, &said) && core_str_find(said, core_str_from_cstr(part)) != CORE_NPOS;
}

static void t_a_run_shows_its_files(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    memset(&book, 0, sizeof book);
    book.used = 2;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_HARVESTING};
    book.rows[1] = (run_ledger_row){.run_id = 20, .issue = 2, .phase = RUN_PHASE_FAILED, .stage = RUN_STAGE_CLONE};
    CHECK(test, run_tools_bench_rows(&book));
    CHECK_EQ_I64(test, run_tools_bench_patch(10, "M 1 2 README.md\n"), EVTEST_OK);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 1, "{\"run\":10}"), EVTEST_OK);
    CHECK(test, shows(1, "run: 10\nissue: 1\nstate: ready\n"));
    CHECK(test, shows(1, "path):\nM 1 2 README.md"));
    CHECK(test, shows(1, "possible now: publish, discard, retry"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, ""), EVTEST_OK);
    CHECK(test, shows(2, "run: 20\nissue: 2\nstate: failed at clone (unknown reason)\n"));
}

static void t_a_run_names_its_protected_files(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    memset(&book, 0, sizeof book);
    memset(&screen, 0, sizeof screen);
    book.used = 1;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_READY, .files = 1, .patch_bytes = 9, .patch = {1}};
    CHECK(test, run_tools_bench_rows(&book));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 1, "{\"run\":10}"), EVTEST_OK);
    CHECK(test, shows(1, "\nprotected files: not known here"));
    screen.guards[0].run_id = 10;
    CHECK(test, run_tools_bench_screen(&screen));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{\"run\":10}"), EVTEST_OK);
    CHECK(test, shows(2, "\nprotected files: none"));
}

static void hold_long_log(const char *leak) {
    memset(&screen, 0, sizeof screen);
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_RUNNING};
    screen.run_id = 10;
    screen.log_count = RUN_OUTPUT_LINES_MAX;
    memset(screen.text, '"', sizeof screen.text);
    screen.text_bytes = RUN_OUTPUT_LINES_MAX * LONG_LINE;
    for (uint32_t line = 1; line <= RUN_OUTPUT_LINES_MAX; line++) screen.text[line * LONG_LINE - 1u] = '\n';
    memcpy(screen.text + (RUN_OUTPUT_LINES_MAX - 1) * LONG_LINE, leak, strlen(leak));
}

static void t_the_longest_log_is_cut_and_hidden(ctest_t *test) {
    static const char leak[] = "open /srv/factory/x sk-abcdefghijklmnop";
    core_str_t said = {.ptr = NULL, .len = 0};
    CHECK(test, run_tools_bench_open(false));
    hold_long_log(leak);
    CHECK(test, run_tools_bench_rows(&book) && run_tools_bench_screen(&screen));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_LOG, 1, "{}"), EVTEST_OK);
    CHECK(test, run_tools_bench_said(1, 0, &said));
    CHECK(test, said.len < RUN_TOOLS_TEXT_BYTES && said.len > RUN_TOOLS_LOG_BYTES - LONG_LINE);
    CHECK(test, shows(1, "run 10: running\nlines 17 to 48 of 48:\n"));
    CHECK(test, shows(1, "\nopen ************** *******************\""));
    CHECK(test, core_str_find(said, core_str_from_cstr("srv")) == CORE_NPOS);
}

static void t_only_the_newest_log_can_be_read(ctest_t *test) {
    CHECK(test, run_tools_bench_open(false));
    memset(&book, 0, sizeof book);
    book.used = 2;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_DISCARDED};
    book.rows[1] = (run_ledger_row){.run_id = 20, .issue = 2, .phase = RUN_PHASE_RUNNING};
    memset(&screen, 0, sizeof screen);
    screen.run_id = 20;
    CHECK(test, run_tools_bench_rows(&book) && run_tools_bench_screen(&screen));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_LOG, 1, "{\"run\":20}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, "run 20: running\nno lines yet"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_LOG, 2, "{\"run\":10}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 1, "only the log of the newest run is kept: run 20"));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_LOG, 3, "{\"run\":15}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(3, 1, "no such run"));
}

static bool leaks(uint16_t tool, const char *part) {
    core_str_t said = {.ptr = NULL, .len = 0};
    if (run_tools_bench_call(tool, 1, "{}") != EVTEST_OK || !run_tools_bench_said(1, 0, &said)) return true;
    return core_str_find(said, core_str_from_cstr(part)) != CORE_NPOS;
}

static void t_the_raw_output_is_in_no_reply(ctest_t *test) {
    static const uint16_t tools[] = {RUN_TOOLS_ISSUES, RUN_TOOLS_RUNS, RUN_TOOLS_RUN, RUN_TOOLS_LOG};
    CHECK(test, run_tools_bench_open(false));
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = (run_ledger_row){.run_id = 10, .issue = 1, .phase = RUN_PHASE_RUNNING};
    memset(&screen, 0, sizeof screen);
    screen.run_id = 10;
    CHECK(test, run_tools_bench_rows(&book) && run_tools_bench_screen(&screen));
    CHECK_EQ_I64(test, run_tools_bench_stored(10, PROC_STREAM_STDOUT, 0xAB), EVTEST_OK);
    CHECK_EQ_I64(test, run_tools_bench_window(10, PROC_STREAM_STDOUT, "rawline\n"), EVTEST_OK);
    CHECK_EQ_I64(test, run_tools_bench_window(10, PROC_STREAM_STDERR, "readable\n"), EVTEST_OK);
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, !leaks(tools[index], "rawline"));
        CHECK(test, !leaks(tools[index], "abab") && !leaks(tools[index], "ABAB"));
        CHECK(test, !leaks(tools[index], "stdout"));
    }
    CHECK(test, leaks(RUN_TOOLS_LOG, "\nreadable"));
}

static bool may_handle(uint16_t kind) {
    return kind == RUN_CALL_ASKED || kind == RUN_ANSWERED || kind == RUN_SHOW_READ || kind == RUN_SAID_READ;
}

static bool may_emit(uint16_t kind) {
    return kind == RUN_CALL_REPLY || kind == RUN_ASKED || kind == RUN_START_ASKED || kind == RUN_PROJECT_ASKED || kind == RUN_AGAIN_ASKED ||
           kind == RUN_SHOW_READ || kind == RUN_SAID_READ || kind == RUN_LIST_ASKED;
}

static void t_the_module_cannot_reach_the_raw_output(ctest_t *test) {
    for (uint32_t index = 0; index < run_tools_module.read_count; index++) {
        CHECK(test, strcmp(run_tools_module.reads[index].selector, "run.output") != 0);
    }
    for (uint32_t index = 0; index < run_tools_module.handler_count; index++) {
        const ev_handler *handler = &run_tools_module.handlers[index];
        CHECK(test, may_handle(handler->kind));
        for (uint32_t emit = 0; emit < handler->emit_count; emit++) {
            CHECK(test, may_emit(handler->emits[emit].kind));
        }
    }
}

CTEST_SUITE("run_tools",
            {"eight_calls_wait_and_the_ninth_is_refused", t_eight_calls_wait_and_the_ninth_is_refused},
            {"an_answer_finds_its_call_by_seq", t_an_answer_finds_its_call_by_seq},
            {"answers_of_others_get_no_reply", t_answers_of_others_get_no_reply},
            {"a_restart_forgets_the_waits", t_a_restart_forgets_the_waits},
            {"a_fresh_list_is_answered_without_an_order", t_a_fresh_list_is_answered_without_an_order},
            {"an_empty_list_is_asked_for_once", t_an_empty_list_is_asked_for_once},
            {"runs_are_read_from_the_ledger", t_runs_are_read_from_the_ledger},
            {"a_run_shows_its_files", t_a_run_shows_its_files},
            {"a_run_names_its_protected_files", t_a_run_names_its_protected_files},
            {"the_longest_log_is_cut_and_hidden", t_the_longest_log_is_cut_and_hidden},
            {"only_the_newest_log_can_be_read", t_only_the_newest_log_can_be_read},
            {"the_raw_output_is_in_no_reply", t_the_raw_output_is_in_no_reply},
            {"the_module_cannot_reach_the_raw_output", t_the_module_cannot_reach_the_raw_output})
