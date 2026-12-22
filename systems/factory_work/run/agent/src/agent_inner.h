#ifndef SYSTEMS_FACTORY_WORK_RUN_AGENT_SRC_AGENT_INNER_H
#define SYSTEMS_FACTORY_WORK_RUN_AGENT_SRC_AGENT_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/agent/agent.h"

enum {
    AGENT_LEX_START = 0,
    AGENT_LEX_VALUE,
    AGENT_LEX_FIRST_KEY,
    AGENT_LEX_KEY,
    AGENT_LEX_COLON,
    AGENT_LEX_FIRST_ITEM,
    AGENT_LEX_AFTER,
    AGENT_LEX_DONE,
    AGENT_LEX_STRING,
    AGENT_LEX_ESCAPE,
    AGENT_LEX_UNICODE,
    AGENT_LEX_NUMBER,
    AGENT_LEX_WORD,
    AGENT_LEX_BAD,
    AGENT_LEX_COUNT
};

enum {
    AGENT_TARGET_NONE = 0,
    AGENT_TARGET_TYPE,
    AGENT_TARGET_TOOL,
    AGENT_TARGET_TOOL_STATE,
    AGENT_TARGET_INPUT,
    AGENT_TARGET_OUTPUT,
    AGENT_TARGET_REASONING,
    AGENT_TARGET_CACHE_READ,
    AGENT_TARGET_CACHE_WRITE,
    AGENT_TARGET_COST,
    AGENT_TARGET_ERROR_TYPE,
    AGENT_TARGET_ERROR_STATUS,
    AGENT_TARGET_ERROR_MESSAGE,
    AGENT_TARGET_COUNT
};

enum { AGENT_NUMBER_INT = 0, AGENT_NUMBER_FRAC, AGENT_NUMBER_EXP_START, AGENT_NUMBER_EXP, AGENT_NUMBER_PHASES };

enum { AGENT_KEY_LONG = AGENT_KEY_BYTES + 1, AGENT_HEX_DIGITS = 4, AGENT_ROUNDS = 3 };

typedef bool (*agent_step_fn)(agent_scan *scan, unsigned char byte);

typedef struct agent_steps {
    agent_step_fn steps[AGENT_LEX_COUNT];
} agent_steps;

bool agent_space(unsigned char byte);
bool agent_digit(unsigned char byte);
void agent_after_value(agent_scan *scan);
void agent_byte(agent_scan *scan, unsigned char byte);
uint8_t agent_target_of(const agent_scan *scan);
bool agent_string_open(agent_scan *scan, bool key);
bool agent_on_string(agent_scan *scan, unsigned char byte);
bool agent_on_escape(agent_scan *scan, unsigned char byte);
bool agent_on_unicode(agent_scan *scan, unsigned char byte);
bool agent_number_open(agent_scan *scan, unsigned char byte);
bool agent_on_number(agent_scan *scan, unsigned char byte);
bool agent_on_word(agent_scan *scan, unsigned char byte);
void agent_number_end(agent_scan *scan);
void agent_error_text(agent_scan *scan);
uint8_t agent_error_of(const agent_scan *scan);

#endif
