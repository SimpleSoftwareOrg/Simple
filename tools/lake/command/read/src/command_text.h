#ifndef TOOLS_LAKE_COMMAND_READ_COMMAND_TEXT_H
#define TOOLS_LAKE_COMMAND_READ_COMMAND_TEXT_H

#include "tools/lake/command/read/command_read.h"

typedef enum {
    COMMAND_PHASE = 0, COMMAND_ID, COMMAND_TIME, COMMAND_SESSION, COMMAND_AGENT, COMMAND_BACKGROUND, COMMAND_KIND, COMMAND_DIGEST,
    COMMAND_SIZE, COMMAND_EXIT, COMMAND_TASK
} command_column;

void command_id_take(core_str_t text, char *value);
void command_letters_start(command_reading *reading);
void command_letters_add(command_reading *reading, const jpull_tok_t *token);
void command_letters_end(command_reading *reading);
void command_opening_read(command_item *item, const jpull_tok_t *token);
void command_notice_read(command_item *item, core_str_t text);

#endif
