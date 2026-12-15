#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const int64_t us_per_s = 1000000;

static bool open_for(const d1_seen_view *seen, const d1_seen_span *span) {
    const d1_seen_rows *rows = seen->rows;
    if (rows == NULL || seen->venue == NULL || span->family >= D1_SEEN_FAMILIES || span->before == NULL) return false;
    return rows->full[span->family] == 0 && rows->overflow == 0;
}

static bool put_lately(const d1_seen_row *row, int64_t now_us) {
    if (row->put_at_us <= 0 || now_us < row->put_at_us) return false;
    return now_us - row->put_at_us < D1_SEEN_AGAIN_S * us_per_s;
}

bool d1_seen_same(const d1_seen_view *seen, const d1_seen_span *span, uint64_t digest) {
    const d1_seen_row *row;
    if (!open_for(seen, span)) return false;
    row = d1_seen_find(seen->rows, span->family, span->before);
    if (row == NULL || row->digest != digest) return false;
    if (d1_seen_inside(seen->rows, span) != 0 || d1_seen_held_inside(seen->venue, span) != 0) return false;
    return d1_seen_venue_has(seen->venue, row) || put_lately(row, seen->now_us);
}

uint32_t d1_seen_copies(const d1_seen_view *seen, const d1_seen_span *span) {
    uint32_t inside = d1_seen_held_inside(seen->venue, span);
    uint32_t copies = (inside + D1_SEEN_GONE_PER_GAP - 1u) / D1_SEEN_GONE_PER_GAP;
    if (copies == 0) return 1;
    return copies < D1_SEEN_COPIES_MAX ? copies : D1_SEEN_COPIES_MAX;
}
