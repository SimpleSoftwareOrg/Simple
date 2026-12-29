#ifndef LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_INTERNAL_H
#define LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_INTERNAL_H

#include "lib/view/drawnsigns/drawnsigns.h"

enum {
    DRAWNSIGNS_SEQUENCE_MAX = 32,
    DRAWNSIGNS_JOIN_PARTS_MAX = 4
};

typedef struct drawnsigns_code {
    uint32_t point;
    size_t bytes;
} drawnsigns_code;

typedef struct drawnsigns_join_query {
    uint32_t parts[DRAWNSIGNS_JOIN_PARTS_MAX];
    uint32_t first_tone;
    uint32_t second_tone;
    uint8_t part_count;
    uint8_t tone_mask;
    uint8_t tone_count;
    uint8_t reserved;
} drawnsigns_join_query;

__attribute__((warn_unused_result)) bool drawnsigns_in_list(const drawnsigns_range *ranges, size_t count, uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_in_bundle(const drawnsigns_bundle *bundle, uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_combining(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_skin(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_regional(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_tag(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_key_base(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_is_emoji_base(uint32_t point);
__attribute__((warn_unused_result)) size_t drawnsigns_tag_flag_bytes(core_str_t text, size_t place);
__attribute__((warn_unused_result)) drawnsigns_code drawnsigns_decode_point(core_str_t text, size_t place);
__attribute__((warn_unused_result)) bool drawnsigns_fonts_have(const screenframe_letters *letters, core_str_t piece);
__attribute__((warn_unused_result)) bool drawnsigns_table_has_single(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_table_has_toned(uint32_t point);
__attribute__((warn_unused_result)) bool drawnsigns_table_has_flag(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool drawnsigns_table_has_join(const drawnsigns_join_query *query);

#endif
