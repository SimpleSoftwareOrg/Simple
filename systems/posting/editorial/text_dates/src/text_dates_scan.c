#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

#include <string.h>

void text_dates_emit(text_dates_ctx *ctx, int32_t local_day, size_t start, size_t end) {
    if (end <= start || end > ctx->text.len) return;
    ctx->joined_at = text_dates_joint(ctx, end);
    if (local_day < 0) return;
    text_dates_out *out = ctx->out;
    for (uint32_t idx = 0u; idx < out->count; idx++) {
        if (out->finds[idx].local_day == local_day) {
            return;
        }
    }
    if (out->count >= (uint32_t)TEXT_DATES_MOST) {
        out->is_cut = 1u;
        return;
    }
    out->finds[out->count] = (text_dates_hit){
        .offset = start,
        .length = end - start,
        .local_day = local_day,
    };
    out->count += 1u;
}

static size_t text_dates_try_digit(text_dates_ctx *ctx, size_t pos) {
    size_t next = text_dates_try_pair(ctx, pos);
    if (next != 0u) return next;
    next = text_dates_try_numeric(ctx, pos);
    if (next != 0u) return next;
    return text_dates_word_row(ctx, pos);
}

static size_t text_dates_step_at(text_dates_ctx *ctx, size_t pos) {
    uint8_t first = text_dates_byte(ctx, pos);
    size_t link_end = text_dates_link_end(ctx, pos, first);
    if (link_end > pos) {
        return link_end;
    }
    size_t next = 0u;
    if (text_dates_is_digit(first)) {
        next = text_dates_try_digit(ctx, pos);
    } else if (text_dates_can_start_month(first)) {
        next = text_dates_month_first(ctx, pos);
    }
    if (next <= pos) {
        return pos + 1u;
    }
    return next;
}

static void text_dates_run_scan(text_dates_ctx *ctx) {
    size_t pos = 0u;
    while (pos < ctx->text.len) {
        pos = text_dates_step_at(ctx, pos);
    }
}

void text_dates_find(const text_dates_ask *ask, text_dates_out *out) {
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof *out);
    if (ask == NULL || ask->text.len == 0u || ask->text.ptr == NULL) {
        return;
    }
    text_dates_ctx ctx = {
        .text = ask->text,
        .near_day = text_dates_clamp_near(ask->near_day),
        .near_year = text_dates_near_year(ask->near_day),
        .out = out,
    };
    text_dates_run_scan(&ctx);
}
