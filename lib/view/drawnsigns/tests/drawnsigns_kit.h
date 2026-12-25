#ifndef LIB_VIEW_DRAWNSIGNS_TESTS_DRAWNSIGNS_KIT_H
#define LIB_VIEW_DRAWNSIGNS_TESTS_DRAWNSIGNS_KIT_H

#include "lib/view/drawnsigns/drawnsigns.h"

const screenframe_letters *drawnsigns_kit_letters(void);
const screenframe_letters *drawnsigns_kit_letters_with_symbols(void);
const drawnsigns_bundle *drawnsigns_kit_bundle(void);
bool drawnsigns_kit_walk_one(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle, drawnsigns_sign *sign);
size_t drawnsigns_kit_walk_count(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle);

#endif
