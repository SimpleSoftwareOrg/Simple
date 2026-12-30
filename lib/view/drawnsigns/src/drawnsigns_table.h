#ifndef LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_TABLE_H
#define LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_TABLE_H

#include <stdint.h>
#include "lib/view/drawnsigns/drawnsigns.h"

enum {
    DRAWNSIGNS_JOIN_PLAIN_BIT = 0x10,
    DRAWNSIGNS_JOIN_DIFF_BIT = 0x20,
    DRAWNSIGNS_JOIN_POS_MASK = 0x0F
};
typedef struct drawnsigns_join_row {
    uint16_t offset;
    uint8_t count;
    uint8_t tone_flags;
} drawnsigns_join_row;
typedef struct drawnsigns_compose_pair {
    uint16_t base;
    uint16_t mark;
    uint8_t utf8[2];
} drawnsigns_compose_pair;

extern const char drawnsigns_table_source_version[];
extern const char drawnsigns_table_source_sha256[];
extern const char drawnsigns_table_emoji_max[];
extern const char drawnsigns_table_symbols_version[];
extern const char drawnsigns_table_unicode_version[];
extern const drawnsigns_range drawnsigns_single_ranges[];
extern const uint32_t drawnsigns_single_range_count;
extern const drawnsigns_range drawnsigns_toned_ranges[];
extern const uint32_t drawnsigns_toned_range_count;
extern const uint16_t drawnsigns_flag_pairs[];
extern const uint32_t drawnsigns_flag_pair_count;
extern const uint32_t drawnsigns_join_parts[];
extern const uint32_t drawnsigns_join_part_count;
extern const drawnsigns_join_row drawnsigns_join_rows[];
extern const uint32_t drawnsigns_join_row_count;
extern const drawnsigns_compose_pair drawnsigns_compose_pairs[];
extern const uint32_t drawnsigns_compose_pair_count;

#endif
