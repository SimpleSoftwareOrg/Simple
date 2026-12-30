#include "lib/view/drawnsigns/src/drawnsigns_internal.h"
#include "lib/view/drawnsigns/src/drawnsigns_table.h"

#include <string.h>

enum { JOIN_PARTS_LEAST = 2, TONES_COMPARED = 2, SEARCH_HALVES = 2 };

enum {
    DRAWNSIGNS_REG_BASE = 0x1F1E6,
    DRAWNSIGNS_FLAG_SHIFT = 8
};

static bool drawnsigns_range_has(const drawnsigns_range *ranges, uint32_t count, uint32_t point) {
    uint32_t low = 0;
    uint32_t high = count;
    while (low < high) {
        uint32_t mid = low + (high - low) / SEARCH_HALVES;
        if (point < ranges[mid].first) {
            high = mid;
        } else if (point > ranges[mid].last) {
            low = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

static bool drawnsigns_flag_has(uint32_t key) {
    uint32_t low = 0;
    uint32_t high = drawnsigns_flag_pair_count;
    while (low < high) {
        uint32_t mid = low + (high - low) / SEARCH_HALVES;
        if (key < drawnsigns_flag_pairs[mid]) {
            high = mid;
        } else if (key > drawnsigns_flag_pairs[mid]) {
            low = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

static int drawnsigns_join_cmp(const drawnsigns_join_query *query, const drawnsigns_join_row *row) {
    if (query->part_count < row->count) return -1;
    if (query->part_count > row->count) return 1;
    for (uint8_t index = 0; index < query->part_count; index++) {
        uint32_t known = drawnsigns_join_parts[row->offset + index];
        if (query->parts[index] < known) return -1;
        if (query->parts[index] > known) return 1;
    }
    return 0;
}

static const drawnsigns_join_row *drawnsigns_join_find(const drawnsigns_join_query *query) {
    uint32_t low = 0;
    uint32_t high = drawnsigns_join_row_count;
    while (low < high) {
        uint32_t mid = low + (high - low) / SEARCH_HALVES;
        int order = drawnsigns_join_cmp(query, &drawnsigns_join_rows[mid]);
        if (order < 0) {
            high = mid;
        } else if (order > 0) {
            low = mid + 1;
        } else {
            return &drawnsigns_join_rows[mid];
        }
    }
    return NULL;
}

static const drawnsigns_compose_pair *drawnsigns_compose_find(uint32_t base, uint32_t mark) {
    uint32_t low = 0;
    uint32_t high = drawnsigns_compose_pair_count;
    while (low < high) {
        uint32_t mid = low + (high - low) / SEARCH_HALVES;
        const drawnsigns_compose_pair *pair = &drawnsigns_compose_pairs[mid];
        if (base < pair->base || (base == pair->base && mark < pair->mark)) {
            high = mid;
        } else if (base > pair->base || mark > pair->mark) {
            low = mid + 1;
        } else {
            return pair;
        }
    }
    return NULL;
}

bool drawnsigns_table_has_single(uint32_t point) {
    return drawnsigns_range_has(drawnsigns_single_ranges, drawnsigns_single_range_count, point);
}

bool drawnsigns_table_has_toned(uint32_t point) {
    return drawnsigns_range_has(drawnsigns_toned_ranges, drawnsigns_toned_range_count, point);
}

bool drawnsigns_table_has_flag(uint32_t first, uint32_t second) {
    if (!drawnsigns_is_regional(first) || !drawnsigns_is_regional(second)) return false;
    uint32_t key = ((first - DRAWNSIGNS_REG_BASE) << DRAWNSIGNS_FLAG_SHIFT) | (second - DRAWNSIGNS_REG_BASE);
    return drawnsigns_flag_has(key);
}

bool drawnsigns_table_has_join(const drawnsigns_join_query *query) {
    if (query == NULL || query->part_count < JOIN_PARTS_LEAST || query->part_count > DRAWNSIGNS_JOIN_PARTS_MAX) return false;
    const drawnsigns_join_row *row = drawnsigns_join_find(query);
    if (row == NULL) return false;
    if (query->tone_mask == 0) return (row->tone_flags & DRAWNSIGNS_JOIN_PLAIN_BIT) != 0;
    if (query->tone_mask != (row->tone_flags & DRAWNSIGNS_JOIN_POS_MASK)) return false;
    if ((row->tone_flags & DRAWNSIGNS_JOIN_DIFF_BIT) == 0) return true;
    return query->tone_count == TONES_COMPARED && query->first_tone != query->second_tone;
}

static bool drawnsigns_compose_two(core_str_t piece, drawnsigns_code *first, drawnsigns_code *second) {
    *first = drawnsigns_decode_point(piece, 0);
    if (first->bytes == 0) return false;
    *second = drawnsigns_decode_point(piece, first->bytes);
    return second->bytes > 0 && first->bytes + second->bytes == piece.len && drawnsigns_is_combining(second->point);
}

bool drawnsigns_compose_sign(const screenframe_letters *letters, core_str_t piece, core_buf_t *out) {
    drawnsigns_code first = {0};
    drawnsigns_code second = {0};
    char encoded[2];
    if (letters == NULL || piece.ptr == NULL || out == NULL) return false;
    if (!drawnsigns_compose_two(piece, &first, &second)) return false;
    const drawnsigns_compose_pair *pair = drawnsigns_compose_find(first.point, second.point);
    if (pair == NULL) return false;
    memcpy(encoded, pair->utf8, sizeof encoded);
    if (!drawnsigns_fonts_have(letters, (core_str_t){.ptr = encoded, .len = sizeof encoded})) return false;
    core_buf_put(out, encoded, sizeof encoded);
    return !core_buf_overflow(out);
}
