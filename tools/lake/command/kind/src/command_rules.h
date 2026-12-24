#ifndef TOOLS_LAKE_COMMAND_KIND_COMMAND_RULES_H
#define TOOLS_LAKE_COMMAND_KIND_COMMAND_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum {
    COMMAND_WRAPPER = 0,
    COMMAND_SHELL,
    COMMAND_INTERPRETER,
    COMMAND_WITH_WORD,
    COMMAND_SILENT,
    COMMAND_LIGHT,
    COMMAND_GIVEN
} command_role;

enum { COMMAND_OPTION_VALUE = 1, COMMAND_OPTION_STOP = 2, COMMAND_OPTION_TEXT = 4 };

typedef struct command_rule {
    const char *names;
    command_role role;
    uint8_t operands;
    const char *flags;
    const char *values;
    const char *long_flags;
    const char *long_values;
} command_rule;

extern const command_rule command_rule_given;

bool command_listed(const char *list, core_str_t word);
const command_rule *command_rule_find(core_str_t name);
uint32_t command_rule_option(const command_rule *rule, core_str_t word);

#endif
