#include "apps/club/face/evening/evening.h"
#include "apps/club/face/lead/lead.h"
#include "apps/club/face/night/src/night_internal.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

bool night_join_bit(uint64_t mask, uint32_t index) {
    return (mask & ((uint64_t)1 << index)) != 0;
}

uint64_t night_join_with_bit(uint64_t mask, uint32_t index) {
    return mask | ((uint64_t)1 << index);
}

static uint8_t night_join_state_of(uint8_t state, const rows_data *data) {
    if (state < NIGHT_READ || state > NIGHT_NOT_FOR_YOU) return NIGHT_FAILED;
    if (state == NIGHT_READ && data == NULL) return NIGHT_FAILED;
    return state;
}

bool night_join_open_inner(night_slot parent, const rows_table *table, rows_data *inner) {
    if (parent.place.end <= parent.place.start || parent.place.end > parent.data->bytes) return false;
    return rows_data_open(inner, parent.data->tail + parent.place.start,
                          parent.place.end - parent.place.start, table);
}

bool night_join_shift_other_day(const night_ctx *ctx, const night_shift_meta *shift) {
    if (!shift->has_night) return false;
    if (!ctx->cal_has_night) return true;
    return !core_str_eq(shift->night, ctx->cal_night);
}

static bool night_join_id_in_bits(const night_ctx *ctx, const rows_data *data, uint64_t bits, core_str_t row_id) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(data, &place); index++) {
        if (!night_join_bit(bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){data, place}, "id", digits), row_id)) return true;
    }
    return false;
}

static bool night_join_event_exists(const night_ctx *ctx, core_str_t event_id) {
    rows_data events;
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &events)) {
        return false;
    }
    return night_join_id_in_bits(ctx, &events, ctx->event_first_bits, event_id);
}

static void night_join_index_events(night_ctx *ctx) {
    rows_data events;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t index = 0;
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &events)) return;
    while (rows_data_next(&events, &place)) {
        if (index < NIGHT_EVENT_ROWS_MAX) {
            core_str_t row_id = night_read_cell(ctx, (night_slot){&events, place}, "id", digits);
            if (row_id.len > 0 && !night_join_id_in_bits(ctx, &events, ctx->event_first_bits, row_id)) {
                ctx->event_first_bits = night_join_with_bit(ctx->event_first_bits, index);
            }
            index += 1;
        } else if (ctx->cal_rest < UINT64_MAX) {
            ctx->cal_rest += 1;
        }
    }
}

static bool night_join_shift_from_before(const night_ctx *ctx, const night_shift_meta *shift) {
    int64_t shown = 0;
    int64_t night = 0;
    if (ctx->one_night || !night_read_parse_i64(ctx->cal_night, &shown)) return false;
    return night_read_parse_i64(shift->night, &night) && night < shown;
}

static void night_join_classify_shift(night_ctx *ctx, uint32_t index, const night_shift_meta *shift) {
    ctx->shift_first_bits = night_join_with_bit(ctx->shift_first_bits, index);
    if (!shift->has_night) {
        if (ctx->one_night) return;
        ctx->shift_undated_bits = night_join_with_bit(ctx->shift_undated_bits, index);
        return;
    }
    if (shift->is_gone && night_join_shift_from_before(ctx, shift)) {
        ctx->shift_running_bits = night_join_with_bit(ctx->shift_running_bits, index);
    }
    if (night_join_shift_other_day(ctx, shift)) return;
    if (shift->is_gone) {
        ctx->shift_missing_bits = night_join_with_bit(ctx->shift_missing_bits, index);
    } else if (!night_join_event_exists(ctx, shift->event)) {
        ctx->shift_orphan_bits = night_join_with_bit(ctx->shift_orphan_bits, index);
    } else {
        ctx->shift_here_bits = night_join_with_bit(ctx->shift_here_bits, index);
    }
}

static void night_join_index_shifts(night_ctx *ctx) {
    rows_place place = {0};
    night_shift_meta shift;
    if (ctx->cal_state != NIGHT_READ || ctx->shift_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        if (!night_read_shift_meta(ctx, (night_slot){&ctx->shift_data, place}, &shift)) continue;
        if (night_join_id_in_bits(ctx, &ctx->shift_data, ctx->shift_first_bits, shift.row_id)) continue;
        night_join_classify_shift(ctx, index, &shift);
    }
}

static void night_join_read_cal_root(night_ctx *ctx) {
    int64_t parsed = 0;
    ctx->cal_root = (rows_place){0};
    if (!rows_data_next(&ctx->cal_data, &ctx->cal_root)) {
        ctx->cal_state = NIGHT_FAILED;
        return;
    }
    ctx->cal_night = night_read_cell(ctx, (night_slot){&ctx->cal_data, ctx->cal_root}, "night", ctx->cal_night_digits);
    ctx->cal_has_night = night_read_parse_i64(ctx->cal_night, &parsed);
    ctx->cal_rest = rows_data_rest(&ctx->cal_data, ctx->cal_root, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    night_join_index_events(ctx);
}

static void night_join_open_sources(night_ctx *ctx, const night_ask *ask) {
    ctx->cal_state = night_join_state_of(ask->calendar_state, ask->calendar);
    ctx->shift_state = night_join_state_of(ask->shifts_state, ask->shifts);
    if (ctx->cal_state != NIGHT_READ) return;
    if (!rows_data_open(&ctx->cal_data, ask->calendar->tail, ask->calendar->bytes, &night_cal_root_table)) {
        ctx->cal_state = NIGHT_FAILED;
        return;
    }
    night_join_read_cal_root(ctx);
    if (ctx->cal_state != NIGHT_READ || ctx->shift_state != NIGHT_READ) return;
    if (!rows_data_open(&ctx->shift_data, ask->shifts->tail, ask->shifts->bytes, &night_shift_table)) {
        ctx->shift_state = NIGHT_FAILED;
        return;
    }
    night_join_index_shifts(ctx);
}

bool night_join_other_seen(const night_ctx *ctx, uint32_t limit_index, core_str_t title) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < limit_index && rows_data_next(&ctx->shift_data, &place); index++) {
        if (!night_join_bit(ctx->shift_orphan_bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){&ctx->shift_data, place}, "title", digits), title)) {
            return true;
        }
    }
    return false;
}

static void night_join_fill_one(rows *builder, const night_ctx *ctx) {
    int32_t shown_night = 0;
    bool has_night = ctx->cal_has_night && night_read_parse_range(ctx->cal_night, WORDS_FIRST_DAY, WORDS_LAST_DAY, &shown_night);
    bool has_today = ctx->has_lead_now || ctx->has_now;
    int32_t today = ctx->has_lead_now ? words_shown_day(ctx->lead_now_utc, VENUE_CALENDAR_UTC_OFFSET_S)
                                      : (ctx->has_now ? words_shown_day(ctx->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) : 0);
    evening_events_ask ask = {.cal_data = &ctx->cal_data, .shift_data = ctx->shift_state == NIGHT_READ ? &ctx->shift_data : NULL,
                              .cal_root = ctx->cal_root, .event_first_bits = ctx->event_first_bits, .shift_here_bits = ctx->shift_here_bits,
                              .cal_rest = ctx->cal_rest, .shown_night = shown_night, .today = today, .has_night = has_night,
                              .has_today = has_today, .has_shifts = ctx->shift_state == NIGHT_READ};
    evening_emit_events(builder, &ask);
}

static void night_join_fill_rest(rows *builder, const night_view *view) {
    if (view->ctx->one_night) {
        night_join_fill_one(builder, view->ctx);
        return;
    }
    night_emit_over(builder, view);
    night_emit_events(builder, view);
}

static void night_join_fill(rows *builder, const void *subject) {
    const night_ctx *ctx = subject;
    night_lead_skip lead = {0};
    night_view view = {.ctx = ctx, .lead = &lead};
    night_emit_root(builder, ctx);
    if (!ctx->one_night) {
        lead_facts facts = {0};
        night_lead_emit(builder, ctx, &facts, &lead);
    }
    if (ctx->cal_state != NIGHT_READ) {
        night_emit_cal_failed(builder);
        return;
    }
    night_emit_calm(builder, &view);
    night_emit_troubles(builder, ctx);
    night_emit_running(builder, &view);
    night_join_fill_rest(builder, &view);
    night_emit_ways(builder, ctx);
}

static void night_join_begin(night_ctx *ctx, const night_ask *ask) {
    ctx->one_night = ask->one_night;
    ctx->now_utc = ask->now_utc;
    ctx->has_now = ask->has_now;
    ctx->lead_now_utc = ask->lead_now_utc;
    ctx->has_lead_now = ask->has_lead_now;
    ctx->running = ask->running;
    ctx->running_state = ask->running_state == NIGHT_NOT_ASKED ? NIGHT_NOT_ASKED : night_join_state_of(ask->running_state, ask->running);
    night_join_open_sources(ctx, ask);
}

void night_fill(rows *builder, const night_ask *ask) {
    night_ctx ctx = {0};
    if (ask == NULL) return;
    night_join_begin(&ctx, ask);
    night_join_fill(builder, &ctx);
}

bool night_join_probed(const night_ask *ask, const night_target *target, const night_probe *probe) {
    night_ctx ctx = {.probe = probe};
    rows_reply reply = {.fill = night_join_fill, .subject = &ctx};
    if (target != NULL && target->bytes != NULL) *target->bytes = 0;
    if (ask == NULL || target == NULL || target->place == NULL || target->bytes == NULL) return false;
    night_join_begin(&ctx, ask);
    return rows_collect(&reply, target->place, target->capacity, target->bytes);
}

bool night_join(const night_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    night_target target = {.place = place, .capacity = capacity, .bytes = bytes};
    return night_join_probed(ask, &target, NULL);
}
