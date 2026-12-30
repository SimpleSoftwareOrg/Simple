#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/agent/src/agent_inner.h"

void agent_begin(agent_scan *scan) {
    memset(scan, 0, sizeof *scan);
}

static bool agent_scan_enums_ok(const agent_scan *scan) {
    if (scan->event >= AGENT_EVENT_COUNT || scan->step_type >= AGENT_STEP_COUNT) return false;
    if (scan->has_text > 1u || scan->line_type > AGENT_LINE_MALFORMED) return false;
    return scan->tool_state <= AGENT_TOOL_ACTIVE;
}

bool agent_scan_ok(const agent_scan *scan) {
    if (scan == NULL || scan->lex >= AGENT_LEX_COUNT || scan->depth > AGENT_DEPTH_MAX) return false;
    if (scan->target >= AGENT_TARGET_COUNT || scan->number_phase >= AGENT_NUMBER_PHASES) return false;
    if (scan->key_len > AGENT_KEY_LONG || scan->capture_len > AGENT_CAPTURE_BYTES) return false;
    return scan->hex_left <= AGENT_HEX_DIGITS && agent_scan_enums_ok(scan);
}

void agent_break(agent_scan *scan) {
    agent_begin(scan);
    scan->line_open = 1;
    scan->lex = AGENT_LEX_BAD;
}

static uint8_t agent_step_kind(const agent_scan *scan) {
    if (scan->step_type == AGENT_STEP_USER_INPUT) return AGENT_LINE_QUIET;
    if (scan->step_type == AGENT_STEP_AGENT_RESPONSE) {
        if (scan->tool_state == AGENT_TOOL_COMPLETED) return AGENT_LINE_ANSWER;
        return scan->tool_state == AGENT_TOOL_ACTIVE ? AGENT_LINE_QUIET : AGENT_LINE_UNKNOWN;
    }
    if (scan->step_type == AGENT_STEP_TOOL) {
        if (scan->tool_state == AGENT_TOOL_COMPLETED || scan->tool_state == AGENT_TOOL_ERROR) return AGENT_LINE_TOOL;
        return scan->tool_state == AGENT_TOOL_ACTIVE ? AGENT_LINE_QUIET : AGENT_LINE_UNKNOWN;
    }
    return AGENT_LINE_UNKNOWN;
}

static uint8_t agent_agy_kind(const agent_scan *scan) {
    if (scan->event == AGENT_EVENT_INIT) return AGENT_LINE_QUIET;
    if (scan->event == AGENT_EVENT_STEP_UPDATE) return agent_step_kind(scan);
    if (scan->event == AGENT_EVENT_RESULT) {
        return scan->tool_state == AGENT_TOOL_COMPLETED ? AGENT_LINE_QUIET : AGENT_LINE_ERROR;
    }
    return AGENT_LINE_UNKNOWN;
}

static uint8_t agent_kind_of(const agent_scan *scan) {
    if (scan->lex == AGENT_LEX_START) return AGENT_LINE_NONE;
    if (scan->lex != AGENT_LEX_DONE || scan->top_object == 0u) return AGENT_LINE_MALFORMED;
    if (scan->event != AGENT_EVENT_NONE) return agent_agy_kind(scan);
    if (scan->line_type == AGENT_LINE_NONE) return AGENT_LINE_UNKNOWN;
    return scan->line_type;
}

static void agent_line_fill(const agent_scan *scan, agent_line *line) {
    memset(line, 0, sizeof *line);
    line->kind = agent_kind_of(scan);
    line->chunk = scan->line_chunk;
    line->offset = scan->line_offset;
    if (line->kind == AGENT_LINE_USAGE || line->kind == AGENT_LINE_ANSWER) {
        memcpy(line->tokens, scan->tokens, sizeof line->tokens);
        line->cost_micro = line->kind == AGENT_LINE_USAGE ? scan->cost_micro : 0u;
        line->has_cost = line->kind == AGENT_LINE_USAGE ? scan->has_cost : 0u;
        line->has_text = line->kind == AGENT_LINE_ANSWER ? scan->has_text : 0u;
    }
    if (line->kind == AGENT_LINE_TOOL) {
        memcpy(line->tool, scan->tool, sizeof line->tool);
        line->tool_state = scan->tool_state == AGENT_TOOL_ACTIVE ? AGENT_TOOL_OTHER : scan->tool_state;
    }
    if (line->kind == AGENT_LINE_ERROR) line->error = agent_error_of(scan);
}

static void agent_line_end(agent_scan *scan, agent_line *line) {
    if (scan->lex == AGENT_LEX_NUMBER) agent_number_end(scan);
    if (scan->lex == AGENT_LEX_WORD) agent_after_value(scan);
    agent_line_fill(scan, line);
    agent_begin(scan);
}

static void agent_line_open(agent_scan *scan, const agent_input *input, size_t index) {
    scan->line_open = 1;
    scan->line_chunk = input->chunk;
    scan->line_offset = core_at_most_u32(input->offset + index, UINT32_MAX);
}

size_t agent_feed(agent_scan *scan, const agent_input *input, agent_line *line) {
    memset(line, 0, sizeof *line);
    if (!agent_scan_ok(scan)) agent_break(scan);
    for (size_t index = 0; index < input->len; index++) {
        unsigned char byte = input->bytes[index];
        if (scan->line_open == 0u) agent_line_open(scan, input, index);
        if (byte != '\n') {
            agent_byte(scan, byte);
            continue;
        }
        agent_line_end(scan, line);
        if (line->kind != AGENT_LINE_NONE) return index + 1u;
    }
    return input->len;
}

bool agent_finish(agent_scan *scan, agent_line *line) {
    memset(line, 0, sizeof *line);
    if (!agent_scan_ok(scan)) agent_break(scan);
    if (scan->line_open == 0u) return false;
    agent_line_end(scan, line);
    return line->kind != AGENT_LINE_NONE;
}
