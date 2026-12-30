#include <string.h>

#include "systems/resilience/watch/outside/src/outside_part.h"

static const uint8_t slot_whats[OUTSIDE_WARN_SLOTS] = {
    [OUTSIDE_SLOT_LATE] = RESILIENCE_WARNS_OUTSIDE_LATE,
    [OUTSIDE_SLOT_FAILED] = RESILIENCE_WARNS_OUTSIDE_FAILED,
    [OUTSIDE_SLOT_RESTORE_LATE] = RESILIENCE_WARNS_RESTORE_LATE,
    [OUTSIDE_SLOT_RESTORE_DIFFERS] = RESILIENCE_WARNS_RESTORE_DIFFERS,
    [OUTSIDE_SLOT_SMALLER] = RESILIENCE_WARNS_SET_SMALLER,
    [OUTSIDE_SLOT_HISTORY_SHORT] = RESILIENCE_WARNS_HISTORY_SHORT,
};

uint8_t outside_slot_to_what(uint32_t slot) {
    if (slot >= OUTSIDE_WARN_SLOTS) return 0;
    return slot_whats[slot];
}

int32_t outside_what_to_slot(uint8_t what) {
    for (int32_t index = 0; index < OUTSIDE_WARN_SLOTS; index++) {
        if (slot_whats[index] == what) return index;
    }
    return -1;
}

static outside_want want_late(const outside_book *book, const outside_row *row, int64_t now_us) {
    outside_want result = {0, false};
    if (row->taken_us > 0) {
        result.since_us = row->taken_us;
        result.active = outside_elapsed_at_least(now_us, row->taken_us, row->copy_limit_s);
        return result;
    }
    if (book->started != 0) result.active = outside_elapsed_at_least(now_us, book->first_start_us, row->copy_limit_s);
    return result;
}

static outside_want want_restore_late(const outside_book *book, const outside_row *row, int64_t now_us) {
    outside_want result = {0, false};
    if (row->equal_us > 0) {
        result.since_us = row->equal_us;
        result.active = outside_elapsed_at_least(now_us, row->equal_us, row->restore_limit_s);
        return result;
    }
    if (book->started != 0) result.active = outside_elapsed_at_least(now_us, book->first_start_us, row->restore_limit_s);
    return result;
}

static outside_want want_smaller(const outside_row *row, int64_t now_us) {
    outside_want result = {0, false};
    uint64_t peak = 0;
    if (row->taken_us <= 0) return result;
    peak = outside_peak_max(row, now_us);
    result.active = outside_smaller_than_nine_tenths(row->bytes, peak);
    result.since_us = row->smaller_since_us > 0 ? row->smaller_since_us : row->taken_us;
    return result;
}

static outside_want want_history(const outside_row *row, int64_t now_us) {
    outside_want result = {0, false};
    if (row->oldest_limit_s == 0 || row->history_bad == 0) return result;
    if (row->oldest_us > 0 && outside_elapsed_at_least(now_us, row->oldest_us, row->oldest_limit_s)) return result;
    if (row->oldest_moved_us > 0 && outside_elapsed_at_least(now_us, row->oldest_moved_us, OUTSIDE_OLDEST_QUIET_S)) {
        return result;
    }
    result.active = true;
    result.since_us = row->history_since_us;
    return result;
}

outside_want outside_want_slot(const outside_book *book, const outside_row *row, uint32_t slot, int64_t now_us) {
    outside_want none = {0, false};
    if (row->configured == 0 || outside_is_open(row)) return none;
    if (slot == OUTSIDE_SLOT_LATE) return want_late(book, row, now_us);
    if (slot == OUTSIDE_SLOT_FAILED) {
        outside_want failed = {row->failed_since_us, row->outcome == RESILIENCE_OUTSIDE_FAILED};
        return failed;
    }
    if (slot == OUTSIDE_SLOT_RESTORE_LATE) return want_restore_late(book, row, now_us);
    if (slot == OUTSIDE_SLOT_RESTORE_DIFFERS) {
        outside_want differs = {row->differs_since_us, row->equal == RESILIENCE_RESTORE_DIFFERS};
        return differs;
    }
    if (slot == OUTSIDE_SLOT_SMALLER) return want_smaller(row, now_us);
    if (slot == OUTSIDE_SLOT_HISTORY_SHORT) return want_history(row, now_us);
    return none;
}

static void emit_warn(outside_emit_ctx *ctx, const outside_row *row, uint32_t slot, int64_t since_us) {
    resilience_warned event;
    memset(&event, 0, sizeof event);
    memcpy(event.set, row->set, RESILIENCE_SET_BYTES);
    event.since_us = since_us;
    event.what = outside_slot_to_what(slot);
    if (!outside_emit_warned(ctx->out, &event)) return;
    outside_book_on_warned(ctx->book, ctx->head, &event);
}

static void emit_end(outside_emit_ctx *ctx, const outside_row *row, uint32_t slot) {
    resilience_over event;
    memset(&event, 0, sizeof event);
    memcpy(event.set, row->set, RESILIENCE_SET_BYTES);
    event.since_us = row->warned_since[slot];
    event.what = outside_slot_to_what(slot);
    event.how = row->configured != 0 ? RESILIENCE_OVER_WELL_AGAIN : RESILIENCE_OVER_TAKEN_OUT;
    if (!outside_emit_over(ctx->out, &event)) return;
    outside_book_on_over(ctx->book, ctx->head, &event);
}

void outside_sync_row(outside_emit_ctx *ctx, outside_row *row) {
    int64_t now_us = ev_time_known(ctx->head) ? ctx->head->time_us : -1;
    for (uint32_t slot = 0; slot < OUTSIDE_WARN_SLOTS; slot++) {
        uint32_t bit = 1u << slot;
        bool is_open = (row->warned_mask & bit) != 0;
        outside_want want = outside_want_slot(ctx->book, row, slot, now_us);
        if (want.active && !is_open) {
            if (ctx->budget->warn_left == 0) continue;
            ctx->budget->warn_left--;
            emit_warn(ctx, row, slot, want.since_us);
        } else if (!want.active && is_open) {
            if (ctx->budget->over_left == 0) continue;
            ctx->budget->over_left--;
            emit_end(ctx, row, slot);
            if (row->used == 0) return;
        }
    }
}

void outside_sync_all(outside_emit_ctx *ctx) {
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        outside_row *row = &ctx->book->rows[index];
        if (row->used == 0) continue;
        outside_sync_row(ctx, row);
    }
}
