#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/agent/src/agent_inner.h"

enum { AGENT_CONTROL = 0x20 };

enum {
    AGENT_KEY_OTHER = 0,
    AGENT_KEY_TYPE,
    AGENT_KEY_PART,
    AGENT_KEY_TOOL,
    AGENT_KEY_STATE,
    AGENT_KEY_STATUS,
    AGENT_KEY_TOKENS,
    AGENT_KEY_INPUT,
    AGENT_KEY_OUTPUT,
    AGENT_KEY_REASONING,
    AGENT_KEY_CACHE,
    AGENT_KEY_READ,
    AGENT_KEY_WRITE,
    AGENT_KEY_COST,
    AGENT_KEY_ERROR,
    AGENT_KEY_NAME,
    AGENT_KEY_MESSAGE,
    AGENT_KEY_DATA,
    AGENT_KEY_STATUS_CODE,
    AGENT_KEY_EVENT,
    AGENT_KEY_STEP_UPDATE,
    AGENT_KEY_STEP_TYPE,
    AGENT_KEY_TOOL_NAME,
    AGENT_KEY_TEXT_DELTA,
    AGENT_KEY_USAGE,
    AGENT_KEY_INPUT_TOKENS,
    AGENT_KEY_OUTPUT_TOKENS,
    AGENT_KEY_THINKING_TOKENS,
    AGENT_KEY_CACHE_READ_TOKENS,
    AGENT_KEY_RESULT
};

typedef struct agent_name {
    const char *text;
    uint8_t value;
} agent_name;

typedef struct agent_route {
    uint8_t target;
    uint8_t keys[AGENT_PATH_MAX];
} agent_route;

static const agent_name agent_keys[] = {
    {"type", AGENT_KEY_TYPE}, {"part", AGENT_KEY_PART}, {"tool", AGENT_KEY_TOOL}, {"state", AGENT_KEY_STATE},
    {"status", AGENT_KEY_STATUS}, {"tokens", AGENT_KEY_TOKENS}, {"input", AGENT_KEY_INPUT}, {"output", AGENT_KEY_OUTPUT},
    {"reasoning", AGENT_KEY_REASONING}, {"cache", AGENT_KEY_CACHE}, {"read", AGENT_KEY_READ}, {"write", AGENT_KEY_WRITE},
    {"cost", AGENT_KEY_COST}, {"error", AGENT_KEY_ERROR}, {"name", AGENT_KEY_NAME}, {"message", AGENT_KEY_MESSAGE},
    {"data", AGENT_KEY_DATA}, {"statusCode", AGENT_KEY_STATUS_CODE},
    {"event", AGENT_KEY_EVENT}, {"step_update", AGENT_KEY_STEP_UPDATE}, {"step_type", AGENT_KEY_STEP_TYPE},
    {"tool_name", AGENT_KEY_TOOL_NAME}, {"text_delta", AGENT_KEY_TEXT_DELTA}, {"usage", AGENT_KEY_USAGE},
    {"input_tokens", AGENT_KEY_INPUT_TOKENS}, {"output_tokens", AGENT_KEY_OUTPUT_TOKENS},
    {"thinking_tokens", AGENT_KEY_THINKING_TOKENS}, {"cache_read_tokens", AGENT_KEY_CACHE_READ_TOKENS},
    {"result", AGENT_KEY_RESULT},
};

static const agent_route agent_routes[] = {
    {AGENT_TARGET_TYPE, {AGENT_KEY_TYPE}},
    {AGENT_TARGET_TOOL, {AGENT_KEY_PART, AGENT_KEY_TOOL}},
    {AGENT_TARGET_TOOL_STATE, {AGENT_KEY_PART, AGENT_KEY_STATE, AGENT_KEY_STATUS}},
    {AGENT_TARGET_INPUT, {AGENT_KEY_PART, AGENT_KEY_TOKENS, AGENT_KEY_INPUT}},
    {AGENT_TARGET_OUTPUT, {AGENT_KEY_PART, AGENT_KEY_TOKENS, AGENT_KEY_OUTPUT}},
    {AGENT_TARGET_REASONING, {AGENT_KEY_PART, AGENT_KEY_TOKENS, AGENT_KEY_REASONING}},
    {AGENT_TARGET_CACHE_READ, {AGENT_KEY_PART, AGENT_KEY_TOKENS, AGENT_KEY_CACHE, AGENT_KEY_READ}},
    {AGENT_TARGET_CACHE_WRITE, {AGENT_KEY_PART, AGENT_KEY_TOKENS, AGENT_KEY_CACHE, AGENT_KEY_WRITE}},
    {AGENT_TARGET_COST, {AGENT_KEY_PART, AGENT_KEY_COST}},
    {AGENT_TARGET_ERROR_TYPE, {AGENT_KEY_ERROR, AGENT_KEY_TYPE}},
    {AGENT_TARGET_ERROR_TYPE, {AGENT_KEY_ERROR, AGENT_KEY_NAME}},
    {AGENT_TARGET_ERROR_STATUS, {AGENT_KEY_ERROR, AGENT_KEY_STATUS}},
    {AGENT_TARGET_ERROR_STATUS, {AGENT_KEY_ERROR, AGENT_KEY_STATUS_CODE}},
    {AGENT_TARGET_ERROR_STATUS, {AGENT_KEY_ERROR, AGENT_KEY_DATA, AGENT_KEY_STATUS_CODE}},
    {AGENT_TARGET_ERROR_MESSAGE, {AGENT_KEY_ERROR, AGENT_KEY_MESSAGE}},
    {AGENT_TARGET_ERROR_MESSAGE, {AGENT_KEY_ERROR, AGENT_KEY_DATA, AGENT_KEY_MESSAGE}},
    {AGENT_TARGET_EVENT, {AGENT_KEY_EVENT}},
    {AGENT_TARGET_STEP_TYPE, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_STEP_TYPE}},
    {AGENT_TARGET_TOOL_STATE, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_STATE}},
    {AGENT_TARGET_TOOL, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_TOOL_NAME}},
    {AGENT_TARGET_TEXT, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_TEXT_DELTA}},
    {AGENT_TARGET_INPUT, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_USAGE, AGENT_KEY_INPUT_TOKENS}},
    {AGENT_TARGET_OUTPUT, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_USAGE, AGENT_KEY_OUTPUT_TOKENS}},
    {AGENT_TARGET_REASONING, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_USAGE, AGENT_KEY_THINKING_TOKENS}},
    {AGENT_TARGET_CACHE_READ, {AGENT_KEY_STEP_UPDATE, AGENT_KEY_USAGE, AGENT_KEY_CACHE_READ_TOKENS}},
    {AGENT_TARGET_TOOL_STATE, {AGENT_KEY_RESULT, AGENT_KEY_STATUS}},
    {AGENT_TARGET_ERROR_MESSAGE, {AGENT_KEY_RESULT, AGENT_KEY_ERROR}},
};

static const agent_name agent_types[] = {
    {"step_start", AGENT_LINE_STEP}, {"tool_use", AGENT_LINE_TOOL}, {"step_finish", AGENT_LINE_USAGE},
    {"text", AGENT_LINE_TEXT}, {"error", AGENT_LINE_ERROR},
};

static const agent_name agent_events[] = {
    {"init", AGENT_EVENT_INIT}, {"step_update", AGENT_EVENT_STEP_UPDATE}, {"result", AGENT_EVENT_RESULT},
};

static const agent_name agent_step_types[] = {
    {"user_input", AGENT_STEP_USER_INPUT}, {"agent_response", AGENT_STEP_AGENT_RESPONSE}, {"tool", AGENT_STEP_TOOL},
};

static const agent_name agent_states[] = {
    {"completed", AGENT_TOOL_COMPLETED}, {"error", AGENT_TOOL_ERROR}, {"DONE", AGENT_TOOL_COMPLETED},
    {"SUCCESS", AGENT_TOOL_COMPLETED}, {"ERROR", AGENT_TOOL_ERROR}, {"ACTIVE", AGENT_TOOL_ACTIVE},
};

static const char agent_escapes[] = "\"\\/bfnrt";
static const char agent_escaped[] = "\"\\/\b\f\n\r\t";

static uint8_t agent_route_depth(const agent_route *route) {
    uint8_t depth = 0;
    while (depth < AGENT_PATH_MAX && route->keys[depth] != AGENT_KEY_OTHER) depth++;
    return depth;
}

uint8_t agent_target_of(const agent_scan *scan) {
    uint64_t above;
    if (scan->depth == 0u || scan->depth > AGENT_PATH_MAX) return AGENT_TARGET_NONE;
    above = ((uint64_t)1 << scan->depth) - 1u;
    if ((scan->arrays & above) != 0u) return AGENT_TARGET_NONE;
    for (size_t index = 0; index < sizeof agent_routes / sizeof agent_routes[0]; index++) {
        const agent_route *route = &agent_routes[index];
        if (agent_route_depth(route) != scan->depth) continue;
        if (memcmp(route->keys, scan->path, scan->depth) == 0) return route->target;
    }
    return AGENT_TARGET_NONE;
}

static bool agent_key_matches(const agent_scan *scan, const char *text) {
    size_t len = strlen(text);
    size_t head = len < AGENT_KEY_BYTES ? len : AGENT_KEY_BYTES;
    if (len != scan->key_len || memcmp(text, scan->key, head) != 0) return false;
    return len < AGENT_KEY_MOST || (unsigned char)text[AGENT_KEY_BYTES] == scan->key_tail;
}

static uint8_t agent_key_id(const agent_scan *scan) {
    if (scan->key_len > AGENT_KEY_MOST) return AGENT_KEY_OTHER;
    for (size_t index = 0; index < sizeof agent_keys / sizeof agent_keys[0]; index++) {
        if (agent_key_matches(scan, agent_keys[index].text)) return agent_keys[index].value;
    }
    return AGENT_KEY_OTHER;
}

static void agent_key_done(agent_scan *scan) {
    if (scan->depth >= 1u && scan->depth <= AGENT_PATH_MAX) scan->path[scan->depth - 1u] = agent_key_id(scan);
    scan->key_len = 0;
    scan->lex = AGENT_LEX_COLON;
}

static uint8_t agent_name_of(const agent_scan *scan, const agent_name *names, size_t count, uint8_t otherwise) {
    for (size_t index = 0; index < count; index++) {
        size_t len = strlen(names[index].text);
        if (len == scan->capture_len && memcmp(names[index].text, scan->capture, len) == 0) return names[index].value;
    }
    return otherwise;
}

static void agent_tool_store(agent_scan *scan) {
    size_t len = scan->capture_len < AGENT_TOOL_BYTES ? scan->capture_len : AGENT_TOOL_BYTES;
    memset(scan->tool, 0, sizeof scan->tool);
    memcpy(scan->tool, scan->capture, len);
}

static void agent_string_meta(agent_scan *scan) {
    size_t types = sizeof agent_types / sizeof agent_types[0];
    size_t events = sizeof agent_events / sizeof agent_events[0];
    size_t steps = sizeof agent_step_types / sizeof agent_step_types[0];
    uint8_t target = scan->target;
    if (target == AGENT_TARGET_TYPE) scan->line_type = agent_name_of(scan, agent_types, types, AGENT_LINE_UNKNOWN);
    if (target == AGENT_TARGET_EVENT) scan->event = agent_name_of(scan, agent_events, events, AGENT_EVENT_OTHER);
    if (target == AGENT_TARGET_STEP_TYPE) scan->step_type = agent_name_of(scan, agent_step_types, steps, AGENT_STEP_OTHER);
}

static void agent_string_store(agent_scan *scan) {
    size_t states = sizeof agent_states / sizeof agent_states[0];
    uint8_t target = scan->target;
    agent_string_meta(scan);
    if (target == AGENT_TARGET_TOOL) agent_tool_store(scan);
    if (target == AGENT_TARGET_TOOL_STATE) scan->tool_state = agent_name_of(scan, agent_states, states, AGENT_TOOL_OTHER);
    if (target == AGENT_TARGET_TEXT) scan->has_text = scan->capture_len > 0u ? 1u : 0u;
    if (target == AGENT_TARGET_ERROR_TYPE || target == AGENT_TARGET_ERROR_MESSAGE) agent_error_text(scan);
    agent_after_value(scan);
}

static void agent_put(agent_scan *scan, unsigned char byte) {
    if (scan->in_key != 0u) {
        if (scan->key_len < AGENT_KEY_BYTES) scan->key[scan->key_len] = byte;
        else if (scan->key_len == AGENT_KEY_BYTES) scan->key_tail = byte;
        if (scan->key_len < AGENT_KEY_LONG) scan->key_len++;
        return;
    }
    if (scan->target == AGENT_TARGET_NONE || scan->capture_len >= AGENT_CAPTURE_BYTES) return;
    scan->capture[scan->capture_len] = byte;
    scan->capture_len++;
}

bool agent_string_open(agent_scan *scan, bool key) {
    scan->in_key = key ? 1u : 0u;
    scan->key_len = 0;
    scan->key_tail = 0;
    scan->capture_len = 0;
    scan->lex = AGENT_LEX_STRING;
    return true;
}

bool agent_on_string(agent_scan *scan, unsigned char byte) {
    if (byte == '"') {
        if (scan->in_key != 0u) agent_key_done(scan);
        else agent_string_store(scan);
        return true;
    }
    if (byte == '\\') {
        scan->lex = AGENT_LEX_ESCAPE;
        return true;
    }
    if (byte < AGENT_CONTROL) {
        scan->lex = AGENT_LEX_BAD;
        return true;
    }
    agent_put(scan, byte);
    return true;
}

bool agent_on_escape(agent_scan *scan, unsigned char byte) {
    const char *found = byte == 0u ? NULL : strchr(agent_escapes, byte);
    if (scan->in_key != 0u) scan->key_len = AGENT_KEY_LONG;
    scan->lex = AGENT_LEX_STRING;
    if (byte == 'u') {
        agent_put(scan, '?');
        scan->hex_left = AGENT_HEX_DIGITS;
        scan->lex = AGENT_LEX_UNICODE;
    } else if (found != NULL) {
        agent_put(scan, (unsigned char)agent_escaped[found - agent_escapes]);
    } else {
        scan->lex = AGENT_LEX_BAD;
    }
    return true;
}

static bool agent_hex(unsigned char byte) {
    return agent_digit(byte) || (byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F');
}

bool agent_on_unicode(agent_scan *scan, unsigned char byte) {
    if (!agent_hex(byte) || scan->hex_left == 0u) {
        scan->lex = AGENT_LEX_BAD;
        return true;
    }
    scan->hex_left--;
    if (scan->hex_left == 0u) scan->lex = AGENT_LEX_STRING;
    return true;
}
