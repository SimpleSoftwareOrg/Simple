#include <string.h>

#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

enum { ORDER_PLACE_NEEDED = 0, ORDER_ROW = 1, ORDER_STOP = 2 };

typedef struct exploreplan_due {
    uint64_t told;
    uint64_t version;
    uint32_t idx;
    uint8_t order;
    bool found;
} exploreplan_due;

static bool may_emit(const ev_head *head, uint8_t has_emitted, int64_t last_emit_us) {
    if (has_emitted == 0) return true;
    if (!ev_time_known(head)) return false;
    return last_emit_us == INT64_MIN || exploreplan_elapsed_s(head->time_us, last_emit_us, EXPLOREPLAN_TARGET_GAP_S);
}

static bool goes_first(const exploreplan_due *due, const exploreplan_due *best) {
    if (!best->found) return true;
    if (due->told != best->told) return due->told < best->told;
    if (due->order != best->order) return due->order < best->order;
    return due->version < best->version;
}

static void look_at_rows(const exploreplan_turn *turn, exploreplan_due *best) {
    const exploreplan_book *book = turn->after;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        exploreplan_due due = {.told = row->told, .version = row->pick.version, .idx = idx, .order = ORDER_ROW, .found = true};
        if (row->used == 0 || row->dirty == 0 || !goes_first(&due, best)) continue;
        const exploreplan_target *target = &book->targets[row->target_idx];
        if (may_emit(turn->head, target->has_emitted, target->last_emit_us)) *best = due;
    }
}

static void look_at_stops(const exploreplan_turn *turn, exploreplan_due *best) {
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        const exploreplan_pending_stop *stop = &turn->after->stops[idx];
        exploreplan_due due = {.told = stop->record.told, .version = stop->record.version, .idx = idx,
                               .order = ORDER_STOP, .found = true};
        if (stop->used == 0) continue;
        if (stop->record.why == EXPLORE_TARGET_PLACE_NEEDED) due.order = ORDER_PLACE_NEEDED;
        if (goes_first(&due, best) && may_emit(turn->head, stop->has_emitted, stop->last_emit_us)) *best = due;
    }
}

static bool emit_due(const exploreplan_turn *turn, const exploreplan_due *due) {
    explore_target record;
    const char *name = turn->after->stops[due->idx].name;
    if (due->order == ORDER_ROW) {
        const exploreplan_row *row = &turn->after->rows[due->idx];
        exploreplan_record_of(turn->after, row, &record);
        name = turn->after->targets[row->target_idx].name;
    } else {
        record = turn->after->stops[due->idx].record;
    }
    unsigned char *tail = exploreplan_emit_target_raw(turn->out, &record, record.name_bytes);
    if (tail == NULL) return false;
    memcpy(tail, name, record.name_bytes);
    ev_commit(turn->out);
    exploreplan_book_on_target(turn->after, turn->head, &record);
    return true;
}

bool exploreplan_emit_pending(const exploreplan_turn *turn) {
    for (uint32_t count = 0; count < EXPLOREPLAN_PER_STEP; count++) {
        exploreplan_due best = {.found = false};
        look_at_rows(turn, &best);
        look_at_stops(turn, &best);
        if (!best.found) return true;
        if (!emit_due(turn, &best)) return false;
    }
    return true;
}
