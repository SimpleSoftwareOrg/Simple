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
    for (uint32_t index = 0; index < BLOCKPAGE_COSTS; index++) sum->cost[index] -= rows->cost[index] * (shown - kept) / shown;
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

static blockpage_end shorten_fold(blockpage *build) {
    uint32_t last = build->count;
    while (last > 1 && build->pieces[last - 1].line) last--;
    if (last <= 1) return (blockpage_end){.verdict = BLOCKPAGE_SPOILT};
    build->folded_from = last - 1;
    return (blockpage_end){.verdict = BLOCKPAGE_FOLD, .block = last - 1};
}

blockpage_end blockpage_shorten(blockpage *build) {
    uint32_t longest = shorten_longest(build);
    if (longest <= BLOCKPAGE_ROWS_LEAST) return shorten_fold(build);
    uint32_t rows = longest - 1;
    build->turns++;
    if (build->turns >= BLOCKPAGE_SHORTER_MOST) rows = BLOCKPAGE_ROWS_LEAST;
    while (rows > BLOCKPAGE_ROWS_LEAST && !shorten_enough(build, rows)) rows--;
    build->rows_most = rows & UINT8_MAX;
    return (blockpage_end){.verdict = BLOCKPAGE_SHORTER, .block = shorten_first(build, rows), .rows = rows};
}
