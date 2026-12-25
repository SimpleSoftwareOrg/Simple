#ifndef LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_INTERNAL_H
#define LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_INTERNAL_H

#include "lib/view/drawnsigns/drawnsigns.h"

bool drawnsigns_in_list(const drawnsigns_range *ranges, size_t count, uint32_t point);
bool drawnsigns_in_bundle(const drawnsigns_bundle *bundle, uint32_t point);
bool drawnsigns_is_combining(uint32_t point);
bool drawnsigns_is_skin(uint32_t point);
bool drawnsigns_is_regional(uint32_t point);
bool drawnsigns_is_tag(uint32_t point);
bool drawnsigns_is_key_base(uint32_t point);
bool drawnsigns_is_emoji_base(uint32_t point);
size_t drawnsigns_tag_flag_bytes(core_str_t text, size_t place);

#endif
