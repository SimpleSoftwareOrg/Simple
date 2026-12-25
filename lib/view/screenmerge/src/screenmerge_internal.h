#ifndef LIB_VIEW_SCREENMERGE_SRC_SCREENMERGE_INTERNAL_H
#define LIB_VIEW_SCREENMERGE_SRC_SCREENMERGE_INTERNAL_H

#include "lib/view/screenmerge/screenmerge.h"

bool screenmerge_sees(const screenmerge_asker *asker, const screenblock_need *need);
const screenblock_row *screenmerge_row_seen(const screenmerge_input *input, core_str_t name);
void screenmerge_settle_block(screenmerge_block *block, const screenmerge_room *room);
core_str_t screenmerge_title(const screenblock_page *page, const screenmerge_room *room);

#endif
