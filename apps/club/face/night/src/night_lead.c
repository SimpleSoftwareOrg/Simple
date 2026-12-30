#include "apps/club/face/night/src/night_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { LEAD_HOUR_SECONDS = 3600, LEAD_MINUTE_SECONDS = 60, LEAD_HOUR_MINUTES = 60 };

static const night_copy lead_event_cells[] = {
    {.name = "title", .key = NIGHT_KEY_TITLE},
    {.name = "start_at", .key = NIGHT_KEY_START_AT, .number = true},
    {.name = "end_at", .key = NIGHT_KEY_END_AT, .number = true},
};
static const night_cells lead_event_cells_all = {lead_event_cells, sizeof lead_event_cells / sizeof *lead_event_cells, {0}};

static const night_copy lead_next_cells[] = {
    {.name = "next_title", .key = NIGHT_KEY_TITLE},
    {.name = "next_start_at", .key = NIGHT_KEY_START_AT, .number = true},
    {.name = "next_end_at", .key = NIGHT_KEY_END_AT, .number = true},
    {.name = "to_next", .key = NIGHT_KEY_TO_NIGHT},
};
static const night_cells lead_next_cells_all = {lead_next_cells, sizeof lead_next_cells / sizeof *lead_next_cells, {0}};

static const night_copy lead_shift_cells[] = {
    {.name = "position_name", .key = NIGHT_KEY_POSITION},
    {.name = "position_number", .key = NIGHT_KEY_POSITION_NUMBER, .number = true},
    {.name = "start_at", .key = NIGHT_KEY_MY_START_AT, .number = true},
    {.name = "end_at", .key = NIGHT_KEY_MY_END_AT, .number = true},
};
static const night_cells lead_shift_cells_all = {lead_shift_cells, sizeof lead_shift_cells / sizeof *lead_shift_cells, {0}};

static void lead_put_wait(rows *builder, int64_t seconds) {
    if (seconds <= 0) return;
    rows_signed_data(builder, NIGHT_KEY_WAIT_HOURS, seconds / LEAD_HOUR_SECONDS);
    rows_signed_data(builder, NIGHT_KEY_WAIT_MINUTES, seconds / LEAD_MINUTE_SECONDS % LEAD_HOUR_MINUTES);
}

static void lead_put_event(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    night_slot slot = night_lead_event(ctx, lead, lead->leading);
    bool from_before = lead->slots[lead->leading].is_running;
    int64_t night = ctx->night;
    int64_t start = 0;
    night_put_cells(builder, ctx, slot, &lead_event_cells_all);
    if (from_before ? night_read_number(ctx, slot, "night_day", &night) : ctx->has_night) {
        night_put_day(builder, ctx, night);
        night_put_night_link(builder, NIGHT_KEY_TO_NIGHT, night);
    }
    night_put_switch(builder, NIGHT_KEY_FROM_BEFORE, from_before);
    if (!night_read_number(ctx, slot, "start_at", &start)) return;
    night_put_switch(builder, NIGHT_KEY_BEGUN, start <= ctx->now_utc);
    lead_put_wait(builder, start - ctx->now_utc);
}

static void lead_put_next(rows *builder, const night_ctx *ctx) {
    night_slot slot = {&ctx->root_data, ctx->root};
    int64_t today = eutime_local_day(ctx->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t night = 0;
    night_put_cells(builder, ctx, slot, &lead_next_cells_all);
    night_put_switch(builder, NIGHT_KEY_FROM_BEFORE, false);
    if (!night_read_number(ctx, slot, "next_day", &night)) return;
    night_put_day(builder, ctx, night);
    if (night >= today) rows_signed_data(builder, NIGHT_KEY_WAIT_DAYS, night - today);
}

static const char *lead_shift_state(const night_lead *lead) {
    if (lead->shift_prio == NIGHT_PRIO_RUNNING) return "running";
    if (lead->shift_prio != NIGHT_PRIO_NONE) return "planned";
    return lead->shift_unknown ? "unknown" : "none";
}

static void lead_put_shift(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    static const night_copy elsewhere[] = {{.name = "title", .key = NIGHT_KEY_MY_EVENT}};
    static const night_cells elsewhere_all = {elsewhere, sizeof elsewhere / sizeof *elsewhere, {0}};
    night_put_word(builder, NIGHT_KEY_MY_STATE, lead_shift_state(lead));
    if (lead->shift_prio == NIGHT_PRIO_NONE) return;
    night_put_cells(builder, ctx, (night_slot){&ctx->shifts, lead->shift_place}, &lead_shift_cells_all);
    if (lead->shift_slot >= lead->shown || lead->shift_slot == lead->leading) return;
    night_put_cells(builder, ctx, night_lead_event(ctx, lead, lead->shift_slot), &elsewhere_all);
}

static void lead_put_cancelled(rows *builder, const night_ctx *ctx, uint32_t skipped) {
    static const night_copy cells[] = {{.name = "id", .key = NIGHT_KEY_ROW},
                                       {.name = "title", .key = NIGHT_KEY_TITLE}};
    static const night_cells cells_all = {cells, sizeof cells / sizeof *cells, {0}};
    rows_place place = {0};
    uint32_t seen = 0;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&ctx->events, &place); index++) {
        night_slot slot = {&ctx->events, place};
        if (!night_bit(ctx->event_first_bits, index) || !night_read_is(ctx, slot, "state", "cancelled")) continue;
        seen++;
        if (seen <= skipped) continue;
        if (seen > skipped + NIGHT_CANCELLED_MAX) return;
        rows_begin(builder, NIGHT_SHAPE_CANCELLED);
        night_put_cells(builder, ctx, slot, &cells_all);
    }
}

static const char *lead_what(const night_ctx *ctx, const night_lead *lead) {
    if (ctx->calendar_state != NIGHT_READ) return "unread";
    if (lead->leading != NIGHT_LEAD_NONE) return "event";
    return lead->has_next ? "next" : "none";
}

static void lead_put_counts(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    static const night_copy first[] = {{.name = "title", .key = NIGHT_KEY_CANCELLED}};
    static const night_cells first_all = {first, sizeof first / sizeof *first, {0}};
    bool nothing = lead->leading == NIGHT_LEAD_NONE && lead->over == 0u;
    bool named = nothing && lead->has_cancelled && lead->has_next;
    rows_unsigned_data(builder, NIGHT_KEY_MORE, lead->more);
    rows_unsigned_data(builder, NIGHT_KEY_OVER, lead->over);
    if (named) night_put_cells(builder, ctx, (night_slot){&ctx->events, lead->cancelled_place}, &first_all);
    if (nothing) lead_put_cancelled(builder, ctx, named ? 1u : 0u);
}

void night_lead_put(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    rows_begin(builder, NIGHT_SHAPE_LEAD);
    night_put_word(builder, NIGHT_KEY_ROW, "lead");
    night_put_word(builder, NIGHT_KEY_WHAT, lead_what(ctx, lead));
    if (lead->leading != NIGHT_LEAD_NONE) lead_put_event(builder, ctx, lead);
    else if (lead->has_next) lead_put_next(builder, ctx);
    lead_put_shift(builder, ctx, lead);
    if (ctx->calendar_state == NIGHT_READ) lead_put_counts(builder, ctx, lead);
}
