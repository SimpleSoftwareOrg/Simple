#ifndef SYSTEMS_FACTORY_WORK_RUN_AGENT_AGENT_H
#define SYSTEMS_FACTORY_WORK_RUN_AGENT_AGENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    AGENT_DEPTH_MAX = 64,
    AGENT_PATH_MAX = 4,
    AGENT_KEY_BYTES = 16,
    AGENT_CAPTURE_BYTES = 64,
    AGENT_TOOL_BYTES = 40,
    AGENT_TOKEN_KINDS = 5,
    AGENT_SCAN_BYTES = 224,
    AGENT_LINE_BYTES = 104,
    AGENT_SCAN_RESERVED = 2,
    AGENT_LINE_RESERVED = 3
};

typedef enum agent_kind {
    AGENT_LINE_NONE = 0,
    AGENT_LINE_STEP,
    AGENT_LINE_TOOL,
    AGENT_LINE_USAGE,
    AGENT_LINE_TEXT,
    AGENT_LINE_ERROR,
    AGENT_LINE_UNKNOWN,
    AGENT_LINE_MALFORMED,
    AGENT_LINE_ANSWER,
    AGENT_LINE_QUIET
} agent_kind;

typedef enum agent_tool_state { AGENT_TOOL_NONE = 0, AGENT_TOOL_COMPLETED, AGENT_TOOL_ERROR, AGENT_TOOL_OTHER } agent_tool_state;

typedef enum agent_error {
    AGENT_ERROR_NONE = 0,
    AGENT_ERROR_AUTH,
    AGENT_ERROR_QUOTA,
    AGENT_ERROR_PROVIDER,
    AGENT_ERROR_OTHER
} agent_error;

typedef enum agent_token {
    AGENT_TOKEN_INPUT = 0,
    AGENT_TOKEN_OUTPUT,
    AGENT_TOKEN_REASONING,
    AGENT_TOKEN_CACHE_READ,
    AGENT_TOKEN_CACHE_WRITE
} agent_token;

typedef struct agent_scan {
    uint64_t arrays;
    uint64_t number;
    uint64_t tokens[AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
    uint32_t line_chunk;
    uint32_t line_offset;
    uint8_t path[AGENT_PATH_MAX];
    uint16_t status;
    int16_t power;
    uint16_t exponent;
    uint8_t lex;
    uint8_t depth;
    uint8_t target;
    uint8_t line_type;
    uint8_t tool_state;
    uint8_t error_flags;
    uint8_t number_phase;
    uint8_t key_len;
    uint8_t capture_len;
    uint8_t hex_left;
    uint8_t line_open;
    uint8_t top_object;
    uint8_t has_cost;
    uint8_t in_key;
    uint8_t negative;
    uint8_t exp_negative;
    uint8_t event;
    uint8_t step_type;
    uint8_t has_text;
    uint8_t key_tail;
    uint8_t reserved[AGENT_SCAN_RESERVED];
    unsigned char key[AGENT_KEY_BYTES];
    unsigned char capture[AGENT_CAPTURE_BYTES];
    char tool[AGENT_TOOL_BYTES];
} agent_scan;

typedef struct agent_line {
    uint64_t tokens[AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
    uint32_t chunk;
    uint32_t offset;
    uint8_t kind;
    uint8_t tool_state;
    uint8_t error;
    uint8_t has_cost;
    uint8_t has_text;
    uint8_t reserved[AGENT_LINE_RESERVED];
    char tool[AGENT_TOOL_BYTES];
} agent_line;

typedef struct agent_input {
    const unsigned char *bytes;
    size_t len;
    uint32_t chunk;
    uint32_t offset;
} agent_input;

_Static_assert(sizeof(agent_scan) == AGENT_SCAN_BYTES, "the scan state is 224 bytes");
_Static_assert(sizeof(agent_scan) % sizeof(uint64_t) == 0, "the scan state is whole words");
_Static_assert(sizeof(agent_line) == AGENT_LINE_BYTES, "a line is 104 bytes");
_Static_assert(offsetof(agent_scan, lex) == 82, "lex stays at 82");
_Static_assert(offsetof(agent_scan, event) == 98, "event starts reserved at 98");
_Static_assert(offsetof(agent_scan, key) == 104, "key stays at 104");
_Static_assert(offsetof(agent_scan, capture) == 120, "capture stays at 120");
_Static_assert(offsetof(agent_scan, tool) == 184, "tool stays at 184");

void agent_begin(agent_scan *scan);
__attribute__((warn_unused_result)) bool agent_scan_ok(const agent_scan *scan);
void agent_break(agent_scan *scan);
__attribute__((warn_unused_result)) size_t agent_feed(agent_scan *scan, const agent_input *input, agent_line *line);
__attribute__((warn_unused_result)) bool agent_finish(agent_scan *scan, agent_line *line);

#endif
