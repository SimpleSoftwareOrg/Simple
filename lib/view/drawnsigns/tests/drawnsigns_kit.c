#include "lib/sim/testfit/testfit.h"
#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"
#include "lib/view/drawnsigns/src/drawnsigns_table.h"

#include <string.h>

enum {
    DRAWNSIGNS_KIT_ARENA = 1048576,
    DRAWNSIGNS_KIT_REG_BASE = 0x1F1E6,
    DRAWNSIGNS_KIT_LOOK_MARK = 0xFE0F,
    DRAWNSIGNS_KIT_ZWJ_MARK = 0x200D,
    DRAWNSIGNS_KIT_FLAG_SHIFT = 8,
    DRAWNSIGNS_KIT_FLAG_LOW = 0xFF
};

static const uint8_t drawnsigns_kit_tone_bits[DRAWNSIGNS_JOIN_PARTS_MAX] = {0x01, 0x02, 0x04, 0x08};

typedef struct drawnsigns_kit_piece_scan {
    drawnsigns_join_query query;
    size_t place;
    bool has_mod;
    bool has_join;
    bool valid;
    uint8_t reserved[5];
} drawnsigns_kit_piece_scan;

static const char drawnsigns_kit_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":768,\"advances\":[0,0,400]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":8593,\"advances\":[1000,1000,1000]},"
    "{\"first\":9633,\"advances\":[600]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[[8203,8203],[12288,12288]],"
    "\"drawnAsNothing\":[[0,31],[127,159],[8203,8207],[8594,8594],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static const char drawnsigns_kit_symbols_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":768,\"advances\":[400,400,400]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":8594,\"advances\":[1000]},"
    "{\"first\":9633,\"advances\":[600]},"
    "{\"first\":10084,\"advances\":[1000]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[],\"drawnAsNothing\":[[0,31],[127,159],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static screenframe_signs drawnsigns_kit_signs;
static screenframe_letters drawnsigns_kit_face;
static screenframe_signs drawnsigns_kit_sym_signs;
static screenframe_letters drawnsigns_kit_sym_face;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char drawnsigns_kit_mem[DRAWNSIGNS_KIT_ARENA];

static bool drawnsigns_kit_load(screenframe_signs *signs, const char *json) {
    core_arena_t arena;
    if (!core_arena_init(&arena, drawnsigns_kit_mem, sizeof drawnsigns_kit_mem)) return false;
    return screenframe_signs_read(signs, core_str_from_cstr(json), &arena);
}

const screenframe_letters *drawnsigns_kit_letters(void) {
    if (drawnsigns_kit_signs.face_count == 0) {
        testfit_sure(drawnsigns_kit_load(&drawnsigns_kit_signs, drawnsigns_kit_json));
        drawnsigns_kit_face = (screenframe_letters){
            .signs = &drawnsigns_kit_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &drawnsigns_kit_face;
}

const screenframe_letters *drawnsigns_kit_letters_with_symbols(void) {
    if (drawnsigns_kit_sym_signs.face_count == 0) {
        testfit_sure(drawnsigns_kit_load(&drawnsigns_kit_sym_signs, drawnsigns_kit_symbols_json));
        drawnsigns_kit_sym_face = (screenframe_letters){
            .signs = &drawnsigns_kit_sym_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &drawnsigns_kit_sym_face;
}

const drawnsigns_bundle *drawnsigns_kit_bundle(void) {
    return drawnsigns_of(core_str_from_cstr("8ae52da769e7"));
}

bool drawnsigns_kit_walk_one(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle, drawnsigns_sign *sign) {
    drawnsigns_walk walk;
    drawnsigns_walk_begin(&walk, text, letters, bundle);
    return drawnsigns_walk_next(&walk, sign);
}

size_t drawnsigns_kit_walk_count(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    size_t count = 0;
    drawnsigns_walk_begin(&walk, text, letters, bundle);
    while (drawnsigns_walk_next(&walk, &sign)) count++;
    return count;
}

static uint32_t drawnsigns_kit_range_total(const drawnsigns_range *ranges, uint32_t count) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < count; index++) {
        total += ranges[index].last - ranges[index].first + 1;
    }
    return total;
}

static bool drawnsigns_kit_range_item(const drawnsigns_range *ranges, uint32_t count, uint32_t index, uint32_t *point) {
    uint32_t left = index;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint32_t span = ranges[slot].last - ranges[slot].first + 1;
        if (left < span) {
            *point = ranges[slot].first + left;
            return true;
        }
        left -= span;
    }
    return false;
}

void drawnsigns_kit_table_counts(drawnsigns_kit_counts *counts) {
    if (counts == NULL) return;
    *counts = (drawnsigns_kit_counts){
        .singles = drawnsigns_kit_range_total(drawnsigns_single_ranges, drawnsigns_single_range_count),
        .toned = drawnsigns_kit_range_total(drawnsigns_toned_ranges, drawnsigns_toned_range_count),
        .flags = drawnsigns_flag_pair_count,
        .joined = drawnsigns_join_row_count,
    };
}

bool drawnsigns_kit_table_single_at(uint32_t index, uint32_t *point) {
    if (point == NULL) return false;
    return drawnsigns_kit_range_item(drawnsigns_single_ranges, drawnsigns_single_range_count, index, point);
}

bool drawnsigns_kit_table_toned_at(uint32_t index, uint32_t *point) {
    if (point == NULL) return false;
    return drawnsigns_kit_range_item(drawnsigns_toned_ranges, drawnsigns_toned_range_count, index, point);
}

bool drawnsigns_kit_table_flag_at(uint32_t index, uint32_t *first, uint32_t *second) {
    if (first == NULL || second == NULL || index >= drawnsigns_flag_pair_count) return false;
    uint16_t key = drawnsigns_flag_pairs[index];
    *first = DRAWNSIGNS_KIT_REG_BASE + (key >> DRAWNSIGNS_KIT_FLAG_SHIFT);
    *second = DRAWNSIGNS_KIT_REG_BASE + (key & DRAWNSIGNS_KIT_FLAG_LOW);
    return true;
}

bool drawnsigns_kit_table_join_at(uint32_t index, uint32_t *parts, uint8_t *count, uint8_t *tone_flags) {
    if (parts == NULL || count == NULL || tone_flags == NULL || index >= drawnsigns_join_row_count) return false;
    const drawnsigns_join_row *row = &drawnsigns_join_rows[index];
    for (uint8_t slot = 0; slot < row->count; slot++) {
        parts[slot] = drawnsigns_join_parts[row->offset + slot];
    }
    *count = row->count;
    *tone_flags = row->tone_flags;
    return true;
}

static bool drawnsigns_kit_scan_tone(drawnsigns_kit_piece_scan *scan, uint32_t point) {
    if (scan->has_mod || scan->query.part_count == 0 || scan->query.part_count > DRAWNSIGNS_JOIN_PARTS_MAX) return false;
    scan->query.tone_mask |= drawnsigns_kit_tone_bits[scan->query.part_count - 1U];
    if (scan->query.tone_count == 0) scan->query.first_tone = point;
    if (scan->query.tone_count == 1) scan->query.second_tone = point;
    if (scan->query.tone_count < UINT8_MAX) scan->query.tone_count++;
    scan->has_mod = true;
    return true;
}

static bool drawnsigns_kit_scan_part(core_str_t piece, drawnsigns_kit_piece_scan *scan) {
    drawnsigns_code code = drawnsigns_decode_point(piece, scan->place);
    if (code.bytes == 0 || code.point == DRAWNSIGNS_KIT_ZWJ_MARK || code.point == DRAWNSIGNS_KIT_LOOK_MARK) return false;
    if (drawnsigns_is_skin(code.point) || scan->query.part_count >= DRAWNSIGNS_JOIN_PARTS_MAX) return false;
    scan->query.parts[scan->query.part_count] = code.point;
    scan->query.part_count++;
    scan->place += code.bytes;
    scan->has_mod = false;
    return true;
}

static bool drawnsigns_kit_scan_step(core_str_t piece, drawnsigns_kit_piece_scan *scan) {
    drawnsigns_code code = drawnsigns_decode_point(piece, scan->place);
    if (code.bytes == 0) return false;
    if (code.point == DRAWNSIGNS_KIT_LOOK_MARK) {
        if (scan->has_mod) return false;
        scan->has_mod = true;
        scan->place += code.bytes;
        return true;
    }
    if (drawnsigns_is_skin(code.point)) {
        scan->place += code.bytes;
        return drawnsigns_kit_scan_tone(scan, code.point);
    }
    if (code.point != DRAWNSIGNS_KIT_ZWJ_MARK) return false;
    scan->has_join = true;
    scan->place += code.bytes;
    return drawnsigns_kit_scan_part(piece, scan);
}

static bool drawnsigns_kit_scan_knows(const drawnsigns_kit_piece_scan *scan) {
    const drawnsigns_join_query *query = &scan->query;
    if (scan->has_join) return drawnsigns_table_has_join(query);
    if (query->part_count != 1) return false;
    if (query->tone_mask == 0) return drawnsigns_table_has_single(query->parts[0]);
    if (query->tone_mask == 1 && query->tone_count == 1) return drawnsigns_table_has_toned(query->parts[0]);
    return false;
}

static bool drawnsigns_kit_regional_knows(core_str_t piece, drawnsigns_code first) {
    drawnsigns_code second = drawnsigns_decode_point(piece, first.bytes);
    return second.bytes > 0 && first.bytes + second.bytes == piece.len &&
           drawnsigns_table_has_flag(first.point, second.point);
}

bool drawnsigns_kit_table_knows(core_str_t piece) {
    if (piece.ptr == NULL || piece.len == 0) return false;
    if (drawnsigns_tag_flag_bytes(piece, 0) == piece.len) return true;
    drawnsigns_code first = drawnsigns_decode_point(piece, 0);
    if (first.bytes == 0) return false;
    if (drawnsigns_is_regional(first.point)) return drawnsigns_kit_regional_knows(piece, first);
    drawnsigns_kit_piece_scan scan = {.valid = true};
    if (!drawnsigns_kit_scan_part(piece, &scan)) return false;
    while (scan.place < piece.len) {
        if (!drawnsigns_kit_scan_step(piece, &scan)) return false;
    }
    return drawnsigns_kit_scan_knows(&scan);
}
