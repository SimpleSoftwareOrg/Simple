#ifndef TOOLS_LAKE_COMMAND_KIND_COMMAND_SCAN_H
#define TOOLS_LAKE_COMMAND_KIND_COMMAND_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/command/kind/command_kind.h"

typedef enum { COMMAND_LIST = 0, COMMAND_SUBSTITUTION, COMMAND_DOUBLE, COMMAND_BRACE, COMMAND_PARENS, COMMAND_INDEX } command_mode;

typedef enum {
    COMMAND_PROGRAM = 0,
    COMMAND_SCRIPT,
    COMMAND_SECOND,
    COMMAND_ARGUMENTS,
    COMMAND_TEST,
    COMMAND_FUNCTION,
    COMMAND_SUBJECT,
    COMMAND_PATTERN
} command_stage;

typedef enum { COMMAND_NO_REDIRECT = 0, COMMAND_TARGET, COMMAND_HEREDOC, COMMAND_HEREDOC_TABS } command_redirect;

command_frame *command_top(command_scan *scan);
char command_byte(const command_scan *scan, size_t offset);
void command_push(command_scan *scan, command_mode mode, size_t bytes, uint32_t parens);
void command_quoted_step(command_scan *scan);
void command_word_step(command_scan *scan);
void command_list_step(command_scan *scan);
void command_word_start(command_scan *scan);
void command_word_end(command_scan *scan);
void command_end(command_scan *scan);

#endif
