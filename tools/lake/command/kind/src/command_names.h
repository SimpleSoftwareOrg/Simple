#ifndef TOOLS_LAKE_COMMAND_KIND_COMMAND_NAMES_H
#define TOOLS_LAKE_COMMAND_KIND_COMMAND_NAMES_H

#include <stdbool.h>

#include "tools/lake/command/kind/command_kind.h"

size_t command_identifier_length(core_str_t text);
core_str_t command_name_text(const command_name *name);
bool command_same_plain(core_str_t raw, core_str_t plain);
void command_name_unknown(command_name *name);
void command_name_file(command_name *name, core_str_t raw);
void command_name_word(command_name *name, core_str_t raw);
void command_name_join(command_name *name, const command_name *word);
void command_pick(command_picks *picks, const command_name *name);
bool command_picks_write(const command_scan *scan, core_buf_t *kind);

#endif
