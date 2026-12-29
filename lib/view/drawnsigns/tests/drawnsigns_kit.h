#ifndef LIB_VIEW_DRAWNSIGNS_TESTS_DRAWNSIGNS_KIT_H
#define LIB_VIEW_DRAWNSIGNS_TESTS_DRAWNSIGNS_KIT_H

#include "lib/view/drawnsigns/src/drawnsigns_internal.h"

typedef struct drawnsigns_kit_counts {
    uint32_t singles;
    uint32_t toned;
    uint32_t flags;
    uint32_t joined;
} drawnsigns_kit_counts;

__attribute__((warn_unused_result)) const screenframe_letters *drawnsigns_kit_letters(void);
__attribute__((warn_unused_result)) const screenframe_letters *drawnsigns_kit_letters_with_symbols(void);
__attribute__((warn_unused_result)) const drawnsigns_bundle *drawnsigns_kit_bundle(void);
__attribute__((warn_unused_result)) bool drawnsigns_kit_walk_one(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle,
                                                                 drawnsigns_sign *sign);
__attribute__((warn_unused_result)) size_t drawnsigns_kit_walk_count(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle);
void drawnsigns_kit_table_counts(drawnsigns_kit_counts *counts);
__attribute__((warn_unused_result)) bool drawnsigns_kit_table_single_at(uint32_t index, uint32_t *point);
__attribute__((warn_unused_result)) bool drawnsigns_kit_table_toned_at(uint32_t index, uint32_t *point);
__attribute__((warn_unused_result)) bool drawnsigns_kit_table_flag_at(uint32_t index, uint32_t *first, uint32_t *second);
__attribute__((warn_unused_result)) bool drawnsigns_kit_table_join_at(uint32_t index, uint32_t *parts, uint8_t *count, uint8_t *tone_flags);
__attribute__((warn_unused_result)) bool drawnsigns_kit_table_knows(core_str_t piece);

#endif
