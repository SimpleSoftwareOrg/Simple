#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/src/screendoc_internal.h"

typedef struct crowd_rows {
    uint8_t parts[SCREENDOC_PARTS_MAX];
} crowd_rows;

static uint8_t crowd_least(const screendoc_source *source) {
    int64_t rows = 0;
    if (!json_get_i64(screendoc_get(source->value, "rows"), &rows) || rows < 0 || rows > SCREENDOC_ROWS_LEAST) return SCREENDOC_ROWS_LEAST;
    return core_at_most_u8((uint64_t)rows, SCREENDOC_ROWS_LEAST);
}

static uint32_t crowd_row(const screendoc *doc) {
    const screendoc_walk *walk = &doc->walk;
    for (uint32_t depth = walk->depth - 1; depth > 0; depth--) {
        if (walk->stops[depth - 1].list_source != SCREENDOC_NO_SOURCE) return walk->stops[depth - 1].child;
    }
    return doc->part_count;
}

static bool crowd_counted(screendoc *doc, const screendoc_feed *feed, crowd_rows *rows) {
    uint32_t count = 0;
    screendoc_walk_begin(doc, feed);
    while (count <= SCREENDOC_CROWD_MAX && screendoc_walk_next(doc) != NULL) {
        uint32_t row = crowd_row(doc);
        count++;
        if (row < doc->part_count) rows->parts[row]++;
    }
    return count > SCREENDOC_CROWD_MAX;
}

static uint32_t crowd_largest(const screendoc *doc, const crowd_rows *rows) {
    uint32_t largest = 0;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        if (rows->parts[index] > rows->parts[largest]) largest = index;
    }
    return largest;
}

void screendoc_crowd(screendoc_judge *judge) {
    screendoc *doc = judge->doc;
    screendoc_feed feed = {.least = true};
    crowd_rows rows = {0};
    if (judge->reason_count > 0) return;
    for (uint32_t index = 0; index < doc->source_count; index++) feed.rows[index] = crowd_least(&doc->sources[index]);
    if (!crowd_counted(doc, &feed, &rows)) return;
    screendoc_say(judge, (screendoc_where){.what = "part", .name = doc->parts[crowd_largest(doc, &rows)].name},
                  "is a row of too many parts. A page shows at least 3 rows of a list (fewer only when \"rows\" of its source says so), and with "
                  "them this screen draws more than 240 parts. Take parts out of the row.");
}
