#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_agent/run_agent.h"

typedef struct cause_case {
    uint16_t kind;
    uint8_t term_kind;
    uint8_t reason;
    int32_t exit_code;
    uint8_t first_error;
    uint32_t lines;
    uint32_t texts;
    uint32_t tools;
    uint8_t cause;
    uint8_t outcome;
} cause_case;

static const cause_case cases[] = {
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_NONE, RUN_AGENT_SUCCESS},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_NONE, 3, 0, 1, RUN_AGENT_CAUSE_NONE, RUN_AGENT_SUCCESS},
    {RUN_PROC_TIMED_OUT, 0, 0, 0, AGENT_ERROR_QUOTA, 3, 1, 0, RUN_AGENT_CAUSE_WALL, RUN_AGENT_TIMEOUT},
    {RUN_PROC_KILLED, 0, PROC_KILL_TIMEOUT_POLICY, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_WALL, RUN_AGENT_TIMEOUT},
    {RUN_PROC_KILLED, 0, PROC_KILL_CANCEL, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_STOPPED, RUN_AGENT_FAILED},
    {RUN_PROC_KILLED, 0, PROC_KILL_LIMIT_EXCEEDED, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_KILLED, RUN_AGENT_CRASHED},
    {RUN_PROC_KILLED, 0, PROC_KILL_SHUTDOWN, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_KILLED, RUN_AGENT_CRASHED},
    {RUN_PROC_UNKNOWN, 0, 0, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_LOST, RUN_AGENT_CRASHED},
    {RUN_LOST, 0, 0, 0, AGENT_ERROR_NONE, 0, 0, 0, RUN_AGENT_CAUSE_LOST, RUN_AGENT_CRASHED},
    {RUN_PROC_START_REFUSED, 0, 0, 0, AGENT_ERROR_NONE, 0, 0, 0, RUN_AGENT_CAUSE_REFUSED, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 1, AGENT_ERROR_QUOTA, 2, 0, 0, RUN_AGENT_CAUSE_QUOTA, RUN_AGENT_QUOTA},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 1, AGENT_ERROR_AUTH, 2, 0, 0, RUN_AGENT_CAUSE_AUTH, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_PROVIDER, 2, 1, 0, RUN_AGENT_CAUSE_PROVIDER, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_OTHER, 2, 1, 0, RUN_AGENT_CAUSE_ERROR, RUN_AGENT_FAILED},
    {RUN_PROC_EXITED, PROC_TERM_SIGNALED, 0, 0, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_SIGNAL, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 137, AGENT_ERROR_NONE, 3, 1, 0, RUN_AGENT_CAUSE_EXIT, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_NONE, 0, 0, 0, RUN_AGENT_CAUSE_EMPTY, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 0, AGENT_ERROR_NONE, 2, 0, 0, RUN_AGENT_CAUSE_SILENT, RUN_AGENT_FAILED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 76, AGENT_ERROR_AUTH, 2, 0, 0, RUN_AGENT_CAUSE_NO_ANSWER, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 76, AGENT_ERROR_NONE, 2, 0, 0, RUN_AGENT_CAUSE_NO_ANSWER, RUN_AGENT_CRASHED},
    {RUN_PROC_EXITED, PROC_TERM_EXITED, 0, 76, AGENT_ERROR_QUOTA, 2, 0, 0, RUN_AGENT_CAUSE_QUOTA, RUN_AGENT_QUOTA},
    {RUN_PROC_TIMED_OUT, 0, 0, 76, AGENT_ERROR_AUTH, 3, 1, 0, RUN_AGENT_CAUSE_WALL, RUN_AGENT_TIMEOUT},
};

static run_agent_table table;

static void fill_reading(void) {
    memset(&table, 0, sizeof table);
    for (uint32_t index = 0; index < RUN_AGENT_SLOTS; index++) {
        table.slots[index].run_id = 100u + index;
        table.slots[index].age = 10u - index;
        table.slots[index].state = RUN_AGENT_SLOT_READING;
    }
}

static agent_line line_of(uint8_t kind, uint8_t state, uint8_t error) {
    agent_line line;
    memset(&line, 0, sizeof line);
    line.kind = kind;
    line.tool_state = state;
    line.error = error;
    return line;
}

static void t_the_room_prefers_free_then_ended_then_oldest(ctest_t *test) {
    memset(&table, 0, sizeof table);
    CHECK_EQ_U64(test, run_agent_room(&table), 0u);
    fill_reading();
    CHECK_EQ_U64(test, run_agent_room(&table), 7u);
    table.slots[3].state = RUN_AGENT_SLOT_ENDED;
    table.slots[3].age = 9u;
    table.slots[5].state = RUN_AGENT_SLOT_ENDED;
    table.slots[5].age = 4u;
    CHECK_EQ_U64(test, run_agent_room(&table), 5u);
    table.slots[6].state = RUN_AGENT_SLOT_FREE;
    CHECK_EQ_U64(test, run_agent_room(&table), 6u);
    CHECK_EQ_U64(test, run_agent_room(NULL), RUN_AGENT_SLOTS);
}

static void t_ids_are_found_by_state(ctest_t *test) {
    fill_reading();
    CHECK_EQ_U64(test, run_agent_index(&table, 104u), 4u);
    CHECK_EQ_U64(test, run_agent_reading(&table, 104u), 4u);
    table.slots[4].state = RUN_AGENT_SLOT_ENDED;
    CHECK_EQ_U64(test, run_agent_index(&table, 104u), 4u);
    CHECK_EQ_U64(test, run_agent_reading(&table, 104u), RUN_AGENT_SLOTS);
    table.slots[4].state = RUN_AGENT_SLOT_FREE;
    CHECK_EQ_U64(test, run_agent_index(&table, 104u), RUN_AGENT_SLOTS);
    CHECK_EQ_U64(test, run_agent_index(&table, 999u), RUN_AGENT_SLOTS);
    CHECK_EQ_U64(test, run_agent_reading(NULL, 104u), RUN_AGENT_SLOTS);
}

static const agent_line counted_lines[] = {
    {.kind = AGENT_LINE_STEP},
    {.kind = AGENT_LINE_TOOL, .tool_state = AGENT_TOOL_ERROR},
    {.kind = AGENT_LINE_TOOL, .tool_state = AGENT_TOOL_COMPLETED},
    {.kind = AGENT_LINE_TEXT},
    {.kind = AGENT_LINE_ERROR, .error = AGENT_ERROR_QUOTA},
    {.kind = AGENT_LINE_ERROR, .error = AGENT_ERROR_AUTH},
    {.kind = AGENT_LINE_UNKNOWN},
    {.kind = AGENT_LINE_MALFORMED},
    {.kind = AGENT_LINE_NONE},
};

static void t_lines_are_counted_by_kind(ctest_t *test) {
    run_agent_tally tally;
    agent_line usage = line_of(AGENT_LINE_USAGE, 0u, 0u);
    memset(&tally, 0, sizeof tally);
    usage.tokens[AGENT_TOKEN_INPUT] = UINT64_MAX - 1u;
    usage.tokens[AGENT_TOKEN_OUTPUT] = 2u;
    usage.cost_micro = 7u;
    run_agent_count(&tally, &usage);
    run_agent_count(&tally, &usage);
    for (uint32_t index = 0; index < sizeof counted_lines / sizeof counted_lines[0]; index++) {
        run_agent_count(&tally, &counted_lines[index]);
    }
    CHECK_EQ_U64(test, tally.lines, 10u);
    CHECK_EQ_U64(test, tally.steps + tally.texts + tally.unknown + tally.malformed, 4u);
    CHECK_EQ_U64(test, tally.tools, 2u);
    CHECK_EQ_U64(test, tally.tool_errors, 1u);
    CHECK_EQ_U64(test, tally.usages, 2u);
    CHECK_EQ_U64(test, tally.tokens[AGENT_TOKEN_INPUT], UINT64_MAX);
    CHECK_EQ_U64(test, tally.tokens[AGENT_TOKEN_OUTPUT], 4u);
    CHECK_EQ_U64(test, tally.cost_micro, 14u);
    CHECK_EQ_U64(test, tally.errors, 2u);
    CHECK_EQ_U64(test, tally.first_error, AGENT_ERROR_QUOTA);
}

static void t_each_end_has_its_cause_and_outcome(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const cause_case *row = &cases[index];
        run_agent_end end = {.exit_code = row->exit_code, .kind = row->kind, .term_kind = row->term_kind, .reason = row->reason};
        run_agent_tally tally = {.lines = row->lines, .texts = row->texts, .tools = row->tools, .first_error = row->first_error};
        uint8_t cause = run_agent_cause(&end, &tally);
        CHECK_EQ_U64(test, cause, row->cause);
        CHECK_EQ_U64(test, run_agent_outcome(cause), row->outcome);
    }
}

CTEST_SUITE("run_agent_table",
            {"the_room_prefers_free_then_ended_then_oldest", t_the_room_prefers_free_then_ended_then_oldest},
            {"ids_are_found_by_state", t_ids_are_found_by_state},
            {"lines_are_counted_by_kind", t_lines_are_counted_by_kind},
            {"each_end_has_its_cause_and_outcome", t_each_end_has_its_cause_and_outcome})
