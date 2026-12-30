#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

void shrun_way_begin(const shrun *run, shrun_way *way, uint16_t word) {
    uint16_t spot = 0;
    if (!core_narrow_u16(word + 1u, &spot) || spot > SHLINE_NODES) {
        way->depth = 0;
        return;
    }
    way->depth = 1;
    way->spot = spot;
    way->limits[0] = (shrun_limit){.end = run->call.line->nodes[word].end, .back = 0};
}

static bool shrun_way_enter(shrun_way *way, uint32_t choice) {
    uint16_t spot = 0;
    if (!core_narrow_u16(choice + 1u, &spot) || spot > SHLINE_NODES) return false;
    way->spot = spot;
    return true;
}

bool shrun_way_next(const shrun *run, shrun_way *way, uint16_t *piece) {
    const shline_node *nodes = run->call.line->nodes;
    uint32_t choice = 0;
    while (way->depth > 0 && way->spot == way->limits[way->depth - 1u].end) {
        way->depth--;
        way->spot = way->limits[way->depth].back;
    }
    if (way->depth == 0) return false;
    *piece = way->spot;
    if (nodes[way->spot].kind != SHLINE_BRACE) {
        way->spot = nodes[way->spot].end;
        return true;
    }
    choice = way->spot + 1u;
    for (uint16_t turn = 0; turn < run->chosen[way->spot]; turn++) choice = nodes[choice].end;
    way->limits[way->depth] = (shrun_limit){.end = nodes[choice].end, .back = nodes[way->spot].end};
    way->depth++;
    return shrun_way_enter(way, choice);
}

static uint16_t choice_count(const shline_node *nodes, uint16_t brace) {
    uint16_t count = 0;
    uint16_t spot = 0;
    if (!core_narrow_u16(brace + 1u, &spot) || spot > SHLINE_NODES) return 0;
    while (spot < nodes[brace].end) {
        count++;
        spot = nodes[spot].end;
    }
    return count;
}

bool shrun_next_choice(shrun *run, uint16_t word) {
    const shline_node *nodes = run->call.line->nodes;
    shrun_way way = {0};
    uint16_t piece = 0;
    uint16_t chosen_brace = UINT16_MAX;
    shrun_way_begin(run, &way, word);
    while (shrun_way_next(run, &way, &piece)) {
        if (nodes[piece].kind != SHLINE_BRACE) continue;
        if (run->chosen[piece] + 1u < choice_count(nodes, piece)) chosen_brace = piece;
    }
    if (chosen_brace == UINT16_MAX) return false;
    run->chosen[chosen_brace]++;
    uint16_t slot = 0;
    if (!core_narrow_u16(chosen_brace + 1u, &slot) || slot > SHLINE_NODES) return false;
    for (; slot < nodes[word].end; slot++) {
        run->chosen[slot] = 0;
    }
    return true;
}
