#ifndef TOOLS_LAKE_TOOLWORDS_SRC_TOOLWORDS_INTERNAL_H
#define TOOLS_LAKE_TOOLWORDS_SRC_TOOLWORDS_INTERNAL_H

#include "tools/lake/toolwords/toolwords.h"

void toolwords_take_called(toolwords *words, const rawfile_record *record);
void toolwords_take_answered(toolwords *words, const rawfile_record *record);
void toolwords_write_open(toolwords *words);
bool toolwords_write_row(toolwords *words, const toolwords_call *call, const worktree_answered *answered);

#endif
