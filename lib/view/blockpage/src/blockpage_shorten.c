#include "lib/base/core/narrow.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

static uint32_t shorten_longest(const blockpage *build) {
    uint32_t longest = 0;
    for (uint32_t place = 0; place < build->count * SCREENDOC_SOURCES_MAX; place++) {
        uint32_t shown = build->pieces[place / SCREENDOC_SOURCES_MAX].shown[place % SCREENDOC_SOURCES_MAX];
        if (shown > longest) longest = shown;
    }
    return longest;
}

static void shorten_less(blockpage_cost *sum, const blockpage_cost *rows, uint64_t shown, uint64_t kept) {
    for (uint32_t index = 0; index < BLOCKPAGE_COSTS; index++) sum->cost[index] -= rows->cost[index] * (shown - kept) / (shown - BLOCKPAGE_ROWS_LEAST);
}

static bool shorten_enough(const blockpage *build, uint32_t rows) {
    blockpage_cost sum;
    blockpage_sum(build, &sum);
    for (uint32_t place = 0; place < build->count * SCREENDOC_SOURCES_MAX; place++) {
        const blockpage_piece *piece = &build->pieces[place / SCREENDOC_SOURCES_MAX];
        uint32_t source = place % SCREENDOC_SOURCES_MAX;
        if (piece->shown[source] > rows) shorten_less(&sum, &piece->rows[source], piece->shown[source], rows);
    }
    return blockpage_within(&sum);
}

static uint32_t shorten_first(const blockpage *build, uint32_t rows) {
    for (uint32_t place = 0; place < build->count * SCREENDOC_SOURCES_MAX; place++) {
        const blockpage_piece *piece = &build->pieces[place / SCREENDOC_SOURCES_MAX];
        if (piece->absent || piece->shown[place % SCREENDOC_SOURCES_MAX] > rows) return place / SCREENDOC_SOURCES_MAX;
    }
    return 0;
}

static bool shorten_heavy(const blockpage *build, uint32_t index) {
    const blockpage_piece *piece = &build->pieces[index];
    blockpage_cost sum = build->own.all;
    if (piece->line) return false;
    for (uint32_t place = 0; place < BLOCKPAGE_COSTS; place++) {
        sum.cost[place] += piece->all.cost[place];
        for (uint32_t source = 0; source < SCREENDOC_SOURCES_MAX; source++) sum.cost[place] -= piece->rows[source].cost[place];
    }
    return !blockpage_within(&sum);
}

static uint32_t shorten_too_heavy(const blockpage *build) {
    uint32_t index = 0;
    while (index < build->count && !shorten_heavy(build, index)) index++;
    return index;
}

static uint32_t shorten_last(const blockpage *build) {
    uint32_t last = build->count;
    while (last > 0 && build->pieces[last - 1].line) last--;
    return last == 0 ? build->count : last - 1;
}

static blockpage_end shorten_fold(blockpage *build, uint32_t index) {
    if (index == build->count) return (blockpage_end){.verdict = BLOCKPAGE_SPOILT};
    build->folded |= (uint32_t)1 << index;
    return (blockpage_end){.verdict = BLOCKPAGE_FOLD, .block = index};
}

blockpage_end blockpage_shorten(blockpage *build) {
    uint32_t heavy = shorten_too_heavy(build);
    uint32_t longest = shorten_longest(build);
    if (heavy < build->count) return shorten_fold(build, heavy);
    if (longest <= BLOCKPAGE_ROWS_LEAST) return shorten_fold(build, shorten_last(build));
    uint32_t rows = longest - 1;
    build->turns++;
    if (build->turns >= BLOCKPAGE_SHORTER_MOST) rows = BLOCKPAGE_ROWS_LEAST;
    while (rows > BLOCKPAGE_ROWS_LEAST && !shorten_enough(build, rows)) rows--;
    build->rows_most = core_at_most_u8(rows, SCREENDOC_ROWS_MAX);
    return (blockpage_end){.verdict = BLOCKPAGE_SHORTER, .block = shorten_first(build, rows), .rows = rows};
}
