#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/agent/src/agent_inner.h"

bool agent_space(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r';
}

bool agent_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool agent_top_array(const agent_scan *scan) {
    return scan->depth > 0u && ((scan->arrays >> (scan->depth - 1u)) & 1u) != 0u;
}

static bool agent_bad(agent_scan *scan) {
    scan->lex = AGENT_LEX_BAD;
    return true;
}

void agent_after_value(agent_scan *scan) {
    scan->target = AGENT_TARGET_NONE;
    scan->lex = scan->depth == 0u ? AGENT_LEX_DONE : AGENT_LEX_AFTER;
}

static bool agent_open(agent_scan *scan, bool array) {
    uint64_t bit;
    if (scan->depth >= AGENT_DEPTH_MAX) return agent_bad(scan);
    if (scan->depth == 0u && !array) scan->top_object = 1;
    bit = (uint64_t)1 << scan->depth;
    scan->arrays = array ? scan->arrays | bit : scan->arrays & ~bit;
    scan->depth++;
    scan->target = AGENT_TARGET_NONE;
    scan->lex = array ? AGENT_LEX_FIRST_ITEM : AGENT_LEX_FIRST_KEY;
    return true;
}

static bool agent_close(agent_scan *scan, bool array) {
    if (scan->depth == 0u || agent_top_array(scan) != array) return agent_bad(scan);
    scan->depth--;
    agent_after_value(scan);
    return true;
}

static bool agent_on_start(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    scan->lex = AGENT_LEX_VALUE;
    return false;
}

static bool agent_on_value(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    scan->target = agent_target_of(scan);
    if (byte == '{' || byte == '[') return agent_open(scan, byte == '[');
    if (byte == '"') return agent_string_open(scan, false);
    if (byte == '-' || agent_digit(byte)) return agent_number_open(scan, byte);
    if (byte >= 'a' && byte <= 'z') {
        scan->lex = AGENT_LEX_WORD;
        return true;
    }
    return agent_bad(scan);
}

static bool agent_on_first_key(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    if (byte == '}') return agent_close(scan, false);
    if (byte == '"') return agent_string_open(scan, true);
    return agent_bad(scan);
}

static bool agent_on_key(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    if (byte == '"') return agent_string_open(scan, true);
    return agent_bad(scan);
}

static bool agent_on_colon(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    if (byte != ':') return agent_bad(scan);
    scan->lex = AGENT_LEX_VALUE;
    return true;
}

static bool agent_on_first_item(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    if (byte == ']') return agent_close(scan, true);
    scan->lex = AGENT_LEX_VALUE;
    return false;
}

static bool agent_on_after(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    if (byte == '}' || byte == ']') return agent_close(scan, byte == ']');
    if (byte != ',') return agent_bad(scan);
    scan->lex = agent_top_array(scan) ? AGENT_LEX_VALUE : AGENT_LEX_KEY;
    return true;
}

static bool agent_on_done(agent_scan *scan, unsigned char byte) {
    if (agent_space(byte)) return true;
    return agent_bad(scan);
}

static bool agent_on_bad(agent_scan *scan, unsigned char byte) {
    (void)scan;
    (void)byte;
    return true;
}

static const agent_steps agent_lexer = {{
    agent_on_start, agent_on_value, agent_on_first_key, agent_on_key, agent_on_colon, agent_on_first_item,
    agent_on_after, agent_on_done, agent_on_string, agent_on_escape, agent_on_unicode, agent_on_number,
    agent_on_word, agent_on_bad}};

void agent_byte(agent_scan *scan, unsigned char byte) {
    for (uint32_t pass = 0; pass < AGENT_ROUNDS; pass++) {
        if (agent_lexer.steps[scan->lex](scan, byte)) return;
    }
}
