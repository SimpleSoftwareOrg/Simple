#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_agent/run_agent.h"

enum { RUN_AGENT_EXIT_NO_ANSWER = 76 };

static uint32_t run_agent_find(const run_agent_table *table, uint64_t run_id, bool reading) {
    if (table == NULL) return RUN_AGENT_SLOTS;
    for (uint32_t index = 0; index < RUN_AGENT_SLOTS; index++) {
        const run_agent_slot *slot = &table->slots[index];
        if (slot->state == RUN_AGENT_SLOT_FREE || slot->run_id != run_id) continue;
        if (!reading || slot->state == RUN_AGENT_SLOT_READING) return index;
    }
    return RUN_AGENT_SLOTS;
}

uint32_t run_agent_index(const run_agent_table *table, uint64_t run_id) {
    return run_agent_find(table, run_id, false);
}

uint32_t run_agent_reading(const run_agent_table *table, uint64_t run_id) {
    return run_agent_find(table, run_id, true);
}

static uint32_t run_agent_oldest(const run_agent_table *table, uint8_t state) {
    uint32_t best = RUN_AGENT_SLOTS;
    for (uint32_t index = 0; index < RUN_AGENT_SLOTS; index++) {
        const run_agent_slot *slot = &table->slots[index];
        if (slot->state != state) continue;
        if (best == RUN_AGENT_SLOTS || slot->age < table->slots[best].age) best = index;
    }
    return best;
}

uint32_t run_agent_room(const run_agent_table *table) {
    uint32_t index;
    if (table == NULL) return RUN_AGENT_SLOTS;
    index = run_agent_oldest(table, RUN_AGENT_SLOT_FREE);
    if (index == RUN_AGENT_SLOTS) index = run_agent_oldest(table, RUN_AGENT_SLOT_ENDED);
    if (index == RUN_AGENT_SLOTS) index = run_agent_oldest(table, RUN_AGENT_SLOT_READING);
    return index;
}

static void run_agent_bump(uint32_t *count) {
    if (*count < UINT32_MAX) (*count)++;
}

static uint64_t run_agent_plus(uint64_t total, uint64_t more) {
    return more > UINT64_MAX - total ? UINT64_MAX : total + more;
}

static void run_agent_usage_add(run_agent_tally *tally, const agent_line *line) {
    for (uint32_t index = 0; index < RUN_AGENT_TOKEN_KINDS; index++) {
        tally->tokens[index] = run_agent_plus(tally->tokens[index], line->tokens[index]);
    }
    if (line->kind == AGENT_LINE_USAGE) {
        tally->cost_micro = run_agent_plus(tally->cost_micro, line->cost_micro);
        if (line->has_cost != 0u) tally->has_cost = RUN_AGENT_COST_SEEN;
    }
    run_agent_bump(&tally->usages);
}

static void run_agent_answer_count(run_agent_tally *tally, const agent_line *line) {
    run_agent_bump(&tally->steps);
    run_agent_usage_add(tally, line);
    if (line->has_text != 0u) run_agent_bump(&tally->texts);
}

static uint32_t *run_agent_counter(run_agent_tally *tally, uint8_t kind) {
    if (kind == AGENT_LINE_STEP) return &tally->steps;
    if (kind == AGENT_LINE_TOOL) return &tally->tools;
    if (kind == AGENT_LINE_TEXT) return &tally->texts;
    if (kind == AGENT_LINE_ERROR) return &tally->errors;
    if (kind == AGENT_LINE_UNKNOWN) return &tally->unknown;
    if (kind == AGENT_LINE_MALFORMED) return &tally->malformed;
    return NULL;
}

void run_agent_count(run_agent_tally *tally, const agent_line *line) {
    uint32_t *counter = run_agent_counter(tally, line->kind);
    if (line->kind == AGENT_LINE_NONE) return;
    run_agent_bump(&tally->lines);
    if (counter != NULL) run_agent_bump(counter);
    if (line->kind == AGENT_LINE_USAGE) run_agent_usage_add(tally, line);
    if (line->kind == AGENT_LINE_ANSWER) run_agent_answer_count(tally, line);
    if (line->kind == AGENT_LINE_TOOL && line->tool_state == AGENT_TOOL_ERROR) run_agent_bump(&tally->tool_errors);
    if (line->kind == AGENT_LINE_ERROR && tally->first_error == AGENT_ERROR_NONE) tally->first_error = line->error;
}

static uint8_t run_agent_kill_cause(uint8_t reason) {
    if (reason == PROC_KILL_TIMEOUT_POLICY) return RUN_AGENT_CAUSE_WALL;
    if (reason == PROC_KILL_CANCEL) return RUN_AGENT_CAUSE_STOPPED;
    return RUN_AGENT_CAUSE_KILLED;
}

static uint8_t run_agent_end_cause(const run_agent_end *end) {
    if (end->kind == RUN_PROC_TIMED_OUT) return RUN_AGENT_CAUSE_WALL;
    if (end->kind == RUN_PROC_KILLED) return run_agent_kill_cause(end->reason);
    if (end->kind == RUN_PROC_UNKNOWN || end->kind == RUN_LOST) return RUN_AGENT_CAUSE_LOST;
    if (end->kind == RUN_PROC_START_REFUSED) return RUN_AGENT_CAUSE_REFUSED;
    return RUN_AGENT_CAUSE_NONE;
}

static bool run_agent_unanswered(const run_agent_end *end, uint8_t error) {
    if (end->term_kind != PROC_TERM_EXITED || end->exit_code != RUN_AGENT_EXIT_NO_ANSWER) return false;
    return error == AGENT_ERROR_NONE || error == AGENT_ERROR_AUTH;
}

static uint8_t run_agent_error_cause(uint8_t error) {
    if (error == AGENT_ERROR_AUTH) return RUN_AGENT_CAUSE_AUTH;
    if (error == AGENT_ERROR_QUOTA) return RUN_AGENT_CAUSE_QUOTA;
    if (error == AGENT_ERROR_PROVIDER) return RUN_AGENT_CAUSE_PROVIDER;
    return RUN_AGENT_CAUSE_ERROR;
}

uint8_t run_agent_cause(const run_agent_end *end, const run_agent_tally *tally) {
    uint8_t cause = run_agent_end_cause(end);
    if (cause != RUN_AGENT_CAUSE_NONE) return cause;
    if (run_agent_unanswered(end, tally->first_error)) return RUN_AGENT_CAUSE_NO_ANSWER;
    if (tally->first_error != AGENT_ERROR_NONE) return run_agent_error_cause(tally->first_error);
    if (end->term_kind != PROC_TERM_EXITED) return RUN_AGENT_CAUSE_SIGNAL;
    if (end->exit_code != 0) return RUN_AGENT_CAUSE_EXIT;
    if (tally->lines == 0u) return RUN_AGENT_CAUSE_EMPTY;
    if (tally->texts == 0u && tally->tools == 0u) return RUN_AGENT_CAUSE_SILENT;
    return RUN_AGENT_CAUSE_NONE;
}

uint8_t run_agent_outcome(uint8_t cause) {
    if (cause == RUN_AGENT_CAUSE_NONE) return RUN_AGENT_SUCCESS;
    if (cause == RUN_AGENT_CAUSE_WALL) return RUN_AGENT_TIMEOUT;
    if (cause == RUN_AGENT_CAUSE_QUOTA) return RUN_AGENT_QUOTA;
    if (cause == RUN_AGENT_CAUSE_STOPPED || cause == RUN_AGENT_CAUSE_ERROR) return RUN_AGENT_FAILED;
    if (cause == RUN_AGENT_CAUSE_SILENT) return RUN_AGENT_FAILED;
    return RUN_AGENT_CRASHED;
}
