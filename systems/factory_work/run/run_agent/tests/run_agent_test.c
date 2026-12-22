#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_agent/tests/agent_bench.h"

enum { RUN = 1000, OTHER = 2000, MANY = 40, STEP_LINE = 22, TOOL_CUT = 20 };

static const char stream[] =
    "{\"type\":\"step_start\",\"part\":{\"type\":\"step-start\"}}\n"
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"completed\"}}}\n"
    "{\"type\":\"step_finish\",\"part\":{\"cost\":0.25,\"tokens\":{\"input\":10,\"output\":20,\"reasoning\":3,"
    "\"cache\":{\"read\":40,\"write\":5}}}}\n"
    "{\"type\":\"text\",\"part\":{\"text\":\"done\"}}\n";

static const char step_line[] = "{\"type\":\"step_start\"}\n";
static char many[MANY * STEP_LINE + 1];

static uint32_t stream_len(void) {
    return (uint32_t)strlen(stream);
}

static uint32_t tool_at(void) {
    return (uint32_t)(strstr(stream, "{\"type\":\"tool_use\"") - stream);
}

static bool streamed(uint64_t run_id) {
    return agent_bench_want(run_id) == EVTEST_OK && agent_bench_chunk(run_id, 0u, stream, stream_len()) == EVTEST_OK;
}

static run_agent_ended ended_of(uint64_t run_id) {
    run_agent_ended ended;
    memset(&ended, 0, sizeof ended);
    (void)agent_bench_find(RUN_AGENT_ENDED, run_id, &ended, sizeof ended);
    return ended;
}

static bool usage_matches(const run_agent_usage *usage) {
    static const uint64_t tokens[RUN_AGENT_TOKEN_KINDS] = {10u, 20u, 3u, 40u, 5u};
    return usage->run_id == RUN && usage->step == 1u && usage->has_cost == 1u && usage->cost_micro == 250000u &&
           memcmp(usage->tokens, tokens, sizeof tokens) == 0;
}

static void t_a_container_want_claims_one_slot(ctest_t *test) {
    const run_agent_slot *slot;
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    slot = agent_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_AGENT_SLOT_READING);
    CHECK_EQ_U64(test, slot->task_id, AGENT_BENCH_TASK);
    CHECK_EQ_U64(test, slot->next_index, 0u);
    CHECK_EQ_U64(test, agent_bench_table()->claims, 1u);
    CHECK_EQ_U64(test, agent_bench_count(), 0u);
}

static bool the_step_is_sent(void) {
    run_agent_step step;
    if (!agent_bench_output(RUN_AGENT_STEP, 0u, &step, sizeof step)) return false;
    return step.run_id == RUN && step.step == 1u && step.chunk == 0u && step.offset == 0u;
}

static bool the_tool_is_sent(void) {
    run_agent_tool tool;
    if (!agent_bench_output(RUN_AGENT_TOOL, 0u, &tool, sizeof tool)) return false;
    if (tool.run_id != RUN || tool.step != 1u || tool.chunk != 0u || tool.offset != tool_at()) return false;
    return tool.state == AGENT_TOOL_COMPLETED && strcmp(tool.name, "shell") == 0;
}

static bool the_usage_is_sent(void) {
    run_agent_usage usage;
    return agent_bench_output(RUN_AGENT_USAGE, 0u, &usage, sizeof usage) && usage_matches(&usage);
}

static bool the_read_is_sent(void) {
    run_agent_read read;
    if (!agent_bench_output(RUN_AGENT_READ, 0u, &read, sizeof read)) return false;
    if (read.run_id != RUN || read.index != 0u || read.records != RUN_AGENT_SCAN_WORDS) return false;
    return read.layout == RUN_AGENT_SCAN_LAYOUT && read.tally.lines == 4u && read.tally.chunks == 1u;
}

static void t_each_line_becomes_its_event(ctest_t *test) {
    CHECK(test, agent_bench_open() && streamed(RUN));
    CHECK_EQ_U64(test, agent_bench_count(), 4u);
    CHECK(test, the_step_is_sent());
    CHECK(test, the_tool_is_sent());
    CHECK(test, the_usage_is_sent());
    CHECK(test, the_read_is_sent());
}

static void t_the_end_carries_the_tally(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open() && streamed(RUN));
    CHECK_EQ_I64(test, agent_bench_exit(RUN, 0, PROC_TERM_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 1u);
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_SUCCESS);
    CHECK_EQ_U64(test, ended.cause, RUN_AGENT_CAUSE_NONE);
    CHECK_EQ_U64(test, ended.task_id, AGENT_BENCH_TASK);
    CHECK_EQ_I64(test, ended.exit_code, 0);
    CHECK_EQ_U64(test, ended.tally.lines, 4u);
    CHECK(test, ended.tally.steps == 1u && ended.tally.tools == 1u && ended.tally.usages == 1u);
    CHECK(test, ended.tally.texts == 1u && ended.tally.chunks == 1u && ended.tally.missing == 0u);
    CHECK_EQ_U64(test, ended.tally.cost_micro, 250000u);
    CHECK_EQ_U64(test, ended.tally.tokens[AGENT_TOKEN_INPUT], 10u);
    CHECK_EQ_U64(test, ended.tally.has_cost, 1u);
    CHECK_EQ_U64(test, agent_bench_slot(RUN)->state, RUN_AGENT_SLOT_ENDED);
}

static void t_a_line_split_across_chunks_is_read_once(ctest_t *test) {
    uint32_t cut = tool_at() + TOOL_CUT;
    run_agent_tool tool;
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, stream, cut), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_STEP), 1u);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_TOOL), 0u);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 1u, stream + cut, stream_len() - cut), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_TOOL), 1u);
    CHECK(test, agent_bench_output(RUN_AGENT_TOOL, 0u, &tool, sizeof tool));
    CHECK_EQ_U64(test, tool.chunk, 0u);
    CHECK_EQ_U64(test, tool.offset, tool_at());
    CHECK_EQ_STR(test, tool.name, "shell");
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_READ), 2u);
    CHECK_EQ_I64(test, agent_bench_exit(RUN, 0, PROC_TERM_EXITED, 2u), EVTEST_OK);
    ended = ended_of(RUN);
    CHECK(test, ended.tally.lines == 4u && ended.tally.malformed == 0u && ended.tally.missing == 0u);
    CHECK_EQ_U64(test, ended.tally.chunks, 2u);
}

static void t_stderr_strangers_and_old_chunks_are_ignored(ctest_t *test) {
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_stderr(RUN, 0u, stream), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(OTHER, 0u, stream, stream_len()), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_count(), 0u);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, stream, stream_len()), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, stream, stream_len()), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_READ), 1u);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_STEP), 1u);
    CHECK_EQ_I64(test, agent_bench_exit(OTHER, 0, PROC_TERM_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 0u);
}

static void t_a_missing_chunk_breaks_one_line(ctest_t *test) {
    static const char first[] = "{\"type\":\"text\"}\n{\"type\":\"te";
    static const char second[] = "st\"}\n";
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, first, sizeof first - 1u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_lost_chunk(RUN, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 2u, second, sizeof second - 1u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 5u, step_line, STEP_LINE), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_exit(RUN, 0, PROC_TERM_EXITED, 6u), EVTEST_OK);
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.tally.texts, 1u);
    CHECK_EQ_U64(test, ended.tally.malformed, 2u);
    CHECK_EQ_U64(test, ended.tally.missing, 3u);
    CHECK_EQ_U64(test, ended.tally.steps, 0u);
    CHECK_EQ_U64(test, ended.tally.chunks, 4u);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_SUCCESS);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_STEP), 0u);
}

static void t_events_past_the_caps_are_counted_unlisted(ctest_t *test) {
    run_agent_read read;
    run_agent_step step;
    for (uint32_t index = 0; index < MANY; index++) memcpy(many + index * STEP_LINE, step_line, STEP_LINE);
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, many, MANY * STEP_LINE), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_STEP), RUN_AGENT_MOST_STEPS);
    CHECK(test, agent_bench_output(RUN_AGENT_READ, 0u, &read, sizeof read));
    CHECK_EQ_U64(test, read.tally.steps, MANY);
    CHECK_EQ_U64(test, read.tally.unlisted, MANY - RUN_AGENT_MOST_STEPS);
    CHECK(test, agent_bench_output(RUN_AGENT_STEP, RUN_AGENT_MOST_STEPS - 1u, &step, sizeof step));
    CHECK_EQ_U64(test, step.step, RUN_AGENT_MOST_STEPS);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 1u, step_line, STEP_LINE), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_STEP), RUN_AGENT_MOST_STEPS + 1u);
    CHECK(test, agent_bench_output(RUN_AGENT_STEP, RUN_AGENT_MOST_STEPS, &step, sizeof step));
    CHECK_EQ_U64(test, step.step, MANY + 1u);
    CHECK(test, step.chunk == 1u && step.offset == 0u);
}

static const char quota_line[] =
    "{\"type\":\"error\",\"error\":{\"type\":\"provider.error\",\"message\":\"individual quota reached\"}}\n";

static bool ended_is(uint64_t run_id, uint8_t outcome, uint8_t cause) {
    run_agent_ended ended = ended_of(run_id);
    return ended.run_id == run_id && ended.outcome == outcome && ended.cause == cause;
}

static bool ran(uint64_t run_id, const char *text, int32_t code, uint8_t term_kind) {
    uint32_t chunks = text == NULL ? 0u : 1u;
    if (agent_bench_want(run_id) != EVTEST_OK) return false;
    if (text != NULL && agent_bench_chunk(run_id, 0u, text, (uint32_t)strlen(text)) != EVTEST_OK) return false;
    return agent_bench_exit(run_id, code, term_kind, chunks) == EVTEST_OK;
}

static void t_a_timeout_is_a_timeout(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open() && streamed(RUN));
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_TIMED_OUT, RUN, 0u), EVTEST_OK);
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_TIMEOUT);
    CHECK_EQ_U64(test, ended.cause, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, ended.signal, AGENT_BENCH_SIGNAL);
    CHECK_EQ_U64(test, ended.tally.lines, 4u);
}

static void t_a_stop_fails_and_other_kills_crash(ctest_t *test) {
    CHECK(test, agent_bench_open() && streamed(RUN) && streamed(RUN + 1u) && streamed(RUN + 2u));
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_KILLED, RUN, PROC_KILL_CANCEL), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_KILLED, RUN + 1u, PROC_KILL_LIMIT_EXCEEDED), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_KILLED, RUN + 2u, PROC_KILL_TIMEOUT_POLICY), EVTEST_OK);
    CHECK(test, ended_is(RUN, RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED));
    CHECK(test, ended_is(RUN + 1u, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_KILLED));
    CHECK(test, ended_is(RUN + 2u, RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL));
    CHECK_EQ_U64(test, ended_of(RUN).signal, AGENT_BENCH_TERM);
}

static void t_lost_and_refused_runs_crash(ctest_t *test) {
    CHECK(test, agent_bench_open());
    for (uint64_t run = RUN; run < RUN + 3u; run++) CHECK_EQ_I64(test, agent_bench_want(run), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_UNKNOWN, RUN, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_START_REFUSED, RUN + 1u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_LOST, RUN + 2u, 0u), EVTEST_OK);
    CHECK(test, ended_is(RUN, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST));
    CHECK(test, ended_is(RUN + 1u, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_REFUSED));
    CHECK(test, ended_is(RUN + 2u, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST));
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 3u);
}

static void t_a_run_the_table_refuses_ends_without_an_event(ctest_t *test) {
    const run_agent_slot *slot;
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_REFUSED, RUN, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 0u);
    slot = agent_bench_slot(RUN);
    CHECK(test, slot != NULL);
    if (slot == NULL) return;
    CHECK_EQ_U64(test, slot->state, RUN_AGENT_SLOT_ENDED);
    CHECK_EQ_U64(test, slot->cause, RUN_AGENT_CAUSE_REFUSED);
}

typedef struct end_case {
    const char *text;
    int32_t code;
    uint8_t term_kind;
    uint8_t outcome;
    uint8_t cause;
} end_case;

static const end_case end_cases[] = {
    {NULL, 0, PROC_TERM_EXITED, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EMPTY},
    {step_line, 0, PROC_TERM_EXITED, RUN_AGENT_FAILED, RUN_AGENT_CAUSE_SILENT},
    {stream, 1, PROC_TERM_EXITED, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT},
    {stream, 0, PROC_TERM_SIGNALED, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_SIGNAL},
    {quota_line, 1, PROC_TERM_EXITED, RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA},
};

static bool case_ends(uint64_t run_id, const end_case *row) {
    return ran(run_id, row->text, row->code, row->term_kind) && ended_is(run_id, row->outcome, row->cause);
}

static void t_the_exit_and_the_lines_decide(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    for (uint32_t index = 0; index < sizeof end_cases / sizeof end_cases[0]; index++) {
        CHECK(test, case_ends(RUN + index, &end_cases[index]));
    }
    ended = ended_of(RUN + 2u);
    CHECK_EQ_I64(test, ended.exit_code, 1);
    ended = ended_of(RUN + 3u);
    CHECK_EQ_U64(test, ended.signal, AGENT_BENCH_SIGNAL);
    ended = ended_of(RUN + 4u);
    CHECK_EQ_U64(test, ended.tally.first_error, AGENT_ERROR_QUOTA);
}

static void t_the_last_line_needs_no_newline(ctest_t *test) {
    static const char last[] = "{\"type\":\"text\",\"part\":{\"text\":\"done\"}}";
    run_agent_ended ended;
    CHECK(test, agent_bench_open() && ran(RUN, last, 0, PROC_TERM_EXITED));
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.tally.lines, 1u);
    CHECK_EQ_U64(test, ended.tally.texts, 1u);
    CHECK_EQ_U64(test, ended.tally.malformed, 0u);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_SUCCESS);
}

static void t_an_end_is_sent_once(ctest_t *test) {
    CHECK(test, agent_bench_open() && streamed(RUN));
    CHECK_EQ_I64(test, agent_bench_exit(RUN, 0, PROC_TERM_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_KILLED, RUN, PROC_KILL_CANCEL), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 1u);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 1u, stream, stream_len()), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_READ), 1u);
    CHECK_EQ_U64(test, agent_bench_slot(RUN)->state, RUN_AGENT_SLOT_ENDED);
}

static void t_a_late_answer_after_a_lost_run_changes_nothing(ctest_t *test) {
    CHECK(test, agent_bench_open() && streamed(RUN));
    CHECK_EQ_I64(test, agent_bench_end(RUN_LOST, RUN, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_KILLED, RUN, PROC_KILL_CANCEL), EVTEST_OK);
    CHECK_EQ_U64(test, agent_bench_kinds(RUN_AGENT_ENDED), 1u);
    CHECK(test, ended_is(RUN, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST));
    CHECK_EQ_U64(test, agent_bench_slot(RUN)->state, RUN_AGENT_SLOT_ENDED);
}

static void t_a_full_table_evicts_ended_then_oldest(ctest_t *test) {
    CHECK(test, agent_bench_open());
    for (uint64_t run = 1u; run <= RUN_AGENT_SLOTS; run++) CHECK_EQ_I64(test, agent_bench_want(run), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_exit(3u, 0, PROC_TERM_EXITED, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_want(9u), EVTEST_OK);
    CHECK(test, agent_bench_slot(3u) == NULL);
    CHECK(test, agent_bench_slot(9u) != NULL);
    CHECK_EQ_U64(test, agent_bench_table()->evicted, 0u);
    CHECK_EQ_I64(test, agent_bench_want(10u), EVTEST_OK);
    CHECK(test, agent_bench_slot(1u) == NULL);
    CHECK(test, agent_bench_slot(10u) != NULL);
    CHECK_EQ_U64(test, agent_bench_table()->evicted, 1u);
    CHECK_EQ_U64(test, agent_bench_table()->claims, 10u);
}

CTEST_SUITE("run_agent",
            {"a_container_want_claims_one_slot", t_a_container_want_claims_one_slot},
            {"each_line_becomes_its_event", t_each_line_becomes_its_event},
            {"the_end_carries_the_tally", t_the_end_carries_the_tally},
            {"a_line_split_across_chunks_is_read_once", t_a_line_split_across_chunks_is_read_once},
            {"stderr_strangers_and_old_chunks_are_ignored", t_stderr_strangers_and_old_chunks_are_ignored},
            {"a_missing_chunk_breaks_one_line", t_a_missing_chunk_breaks_one_line},
            {"events_past_the_caps_are_counted_unlisted", t_events_past_the_caps_are_counted_unlisted},
            {"a_timeout_is_a_timeout", t_a_timeout_is_a_timeout},
            {"a_stop_fails_and_other_kills_crash", t_a_stop_fails_and_other_kills_crash},
            {"lost_and_refused_runs_crash", t_lost_and_refused_runs_crash},
            {"a_run_the_table_refuses_ends_without_an_event", t_a_run_the_table_refuses_ends_without_an_event},
            {"the_exit_and_the_lines_decide", t_the_exit_and_the_lines_decide},
            {"the_last_line_needs_no_newline", t_the_last_line_needs_no_newline},
            {"an_end_is_sent_once", t_an_end_is_sent_once},
            {"a_late_answer_after_a_lost_run_changes_nothing", t_a_late_answer_after_a_lost_run_changes_nothing},
            {"a_full_table_evicts_ended_then_oldest", t_a_full_table_evicts_ended_then_oldest})
