#include "apps/club/face/night/src/night_internal.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

bool night_bit(uint64_t mask, uint32_t index) {
    return (mask & ((uint64_t)1 << index)) != 0;
}

uint64_t night_with_bit(uint64_t mask, uint32_t index) {
    return mask | ((uint64_t)1 << index);
}

static uint8_t join_state_of(uint8_t state, const rows_data *data) {
    if (state < NIGHT_READ || state > NIGHT_NOT_FOR_YOU) return NIGHT_FAILED;
    return state == NIGHT_READ && data == NULL ? NIGHT_FAILED : state;
}

static bool join_id_in_bits(const night_ctx *ctx, const rows_data *data, uint64_t bits, core_str_t row_id) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(data, &place); index++) {
        if (!night_bit(bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){data, place}, "id", digits), row_id)) return true;
    }
    return false;
}

static void join_index_events(night_ctx *ctx) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; rows_data_next(&ctx->events, &place); index++) {
        if (index >= NIGHT_EVENT_ROWS_MAX) {
            ctx->rest += ctx->rest < UINT64_MAX ? 1u : 0u;
            continue;
        }
        core_str_t row_id = night_read_cell(ctx, (night_slot){&ctx->events, place}, "id", digits);
        if (row_id.len == 0 || join_id_in_bits(ctx, &ctx->events, ctx->event_first_bits, row_id)) continue;
        ctx->event_first_bits = night_with_bit(ctx->event_first_bits, index);
    }
}

static void join_read_calendar(night_ctx *ctx, const rows_data *calendar) {
    uint32_t bytes = 0;
    if (!rows_data_open(&ctx->root_data, calendar->tail, calendar->bytes, &calendar_view_night_table) ||
        !rows_data_next(&ctx->root_data, &ctx->root)) {
        ctx->calendar_state = NIGHT_FAILED;
        return;
    }
    ctx->has_night = night_read_number(ctx, (night_slot){&ctx->root_data, ctx->root}, "night_day", &ctx->night);
    ctx->rest = rows_data_rest(&ctx->root_data, ctx->root, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    bytes = ctx->root.end - ctx->root.start;
    if (rows_data_open(&ctx->events, ctx->root_data.tail + ctx->root.start, bytes, &night_from_event)) join_index_events(ctx);
}

static void join_place_shift(night_ctx *ctx, uint32_t index, night_slot slot, int64_t night) {
    char digits[ROWS_DIGITS_BYTES];
    bool gone = night_read_is(ctx, slot, "state", "gone");
    if (gone && !ctx->one_night && ctx->has_night && night < ctx->night) ctx->shift_running_bits = night_with_bit(ctx->shift_running_bits, index);
    if (!ctx->has_night || night != ctx->night) return;
    if (gone) {
        ctx->shift_missing_bits = night_with_bit(ctx->shift_missing_bits, index);
    } else if (join_id_in_bits(ctx, &ctx->events, ctx->event_first_bits, night_read_cell(ctx, slot, "event", digits))) {
        ctx->shift_here_bits = night_with_bit(ctx->shift_here_bits, index);
    } else {
        ctx->shift_orphan_bits = night_with_bit(ctx->shift_orphan_bits, index);
    }
}

static void join_index_shift(night_ctx *ctx, uint32_t index, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t night = 0;
    bool dated = night_read_cell(ctx, slot, "night_day", digits).ptr != NULL;
    if (dated && !night_read_number(ctx, slot, "night_day", &night)) return;
    if (night_read_cell(ctx, slot, "event", digits).len == 0) return;
    core_str_t row_id = night_read_cell(ctx, slot, "id", digits);
    if (row_id.len == 0 || join_id_in_bits(ctx, &ctx->shifts, ctx->shift_first_bits, row_id)) return;
    ctx->shift_first_bits = night_with_bit(ctx->shift_first_bits, index);
    if (dated) {
        join_place_shift(ctx, index, slot, night);
    } else if (!ctx->one_night) {
        ctx->shift_undated_bits = night_with_bit(ctx->shift_undated_bits, index);
    }
}

static void join_begin(night_ctx *ctx, const night_ask *ask) {
    rows_place place = {0};
    ctx->one_night = ask->one_night;
    ctx->now_utc = ask->now_utc;
    ctx->running = ask->running;
    ctx->running_state = ask->running_state == NIGHT_NOT_ASKED ? NIGHT_NOT_ASKED : join_state_of(ask->running_state, ask->running);
    ctx->calendar_state = join_state_of(ask->calendar_state, ask->calendar);
    ctx->shifts_state = join_state_of(ask->shifts_state, ask->shifts);
    if (ctx->calendar_state == NIGHT_READ) join_read_calendar(ctx, ask->calendar);
    if (ctx->calendar_state != NIGHT_READ || ctx->shifts_state != NIGHT_READ) return;
    ctx->shifts = *ask->shifts;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shifts, &place); index++) {
        join_index_shift(ctx, index, (night_slot){&ctx->shifts, place});
    }
}

static const night_copy join_root_cells[] = {
    {.name = "night_day", .key = NIGHT_KEY_NIGHT_DAY, .number = true},
    {.name = "events_count", .key = NIGHT_KEY_EVENTS, .number = true},
    {.name = "earlier_day", .key = NIGHT_KEY_EARLIER, .number = true},
    {.name = "later_day", .key = NIGHT_KEY_LATER, .number = true},
    {.name = "to_earlier", .key = NIGHT_KEY_TO_EARLIER},
    {.name = "to_later", .key = NIGHT_KEY_TO_LATER},
};
static const night_cells join_root_cells_all = {join_root_cells, sizeof join_root_cells / sizeof *join_root_cells, {0}};

static const night_copy join_next_cells[] = {
    {.name = "next_title", .key = NIGHT_KEY_NEXT_TITLE},
    {.name = "next_day", .key = NIGHT_KEY_NEXT_DAY, .number = true},
    {.name = "next_in_days_count", .key = NIGHT_KEY_NEXT_IN_DAYS, .number = true},
    {.name = "to_next", .key = NIGHT_KEY_TO_NEXT},
};
static const night_cells join_next_cells_all = {join_next_cells, sizeof join_next_cells / sizeof *join_next_cells, {0}};

static void join_put_next(rows *builder, const night_ctx *ctx, night_slot root) {
    int64_t number = 0;
    if (night_read_number(ctx, root, "events_count", &number) && number > 0) return;
    night_put_cells(builder, ctx, root, &join_next_cells_all);
    if (night_read_number(ctx, root, "next_day", &number)) night_put_switch(builder, NIGHT_KEY_NEXT_OTHER_YEAR, night_other_year(ctx, number));
}

static void join_put_root(rows *builder, const night_ctx *ctx) {
    night_slot root = {&ctx->root_data, ctx->root};
    rows_begin(builder, NIGHT_SHAPE_NIGHT);
    night_put_word(builder, NIGHT_KEY_ROW, "night");
    if (ctx->calendar_state != NIGHT_READ) return;
    night_put_cells(builder, ctx, root, &join_root_cells_all);
    join_put_next(builder, ctx, root);
    rows_unsigned_data(builder, NIGHT_KEY_LEFT_OUT, ctx->rest);
}

static void join_fill(rows *builder, const void *subject) {
    const night_ctx *ctx = subject;
    night_lead lead = {.leading = NIGHT_LEAD_NONE, .shift_slot = NIGHT_LEAD_NONE};
    join_put_root(builder, ctx);
    if (!ctx->one_night) {
        night_choose(ctx, &lead);
        night_lead_put(builder, ctx, &lead);
    }
    night_troubles_put(builder, ctx);
    if (ctx->calendar_state == NIGHT_READ) night_events_put(builder, ctx, &lead);
}

void night_fill(rows *builder, const night_ask *ask) {
    night_ctx ctx = {0};
    if (ask == NULL) return;
    join_begin(&ctx, ask);
    join_fill(builder, &ctx);
}

bool night_join_probed(const night_ask *ask, const night_target *target, const night_probe *probe) {
    night_ctx ctx = {.probe = probe};
    rows_reply reply = {.fill = join_fill, .subject = &ctx};
    if (target != NULL && target->bytes != NULL) *target->bytes = 0;
    if (ask == NULL || target == NULL || target->place == NULL || target->bytes == NULL) return false;
    join_begin(&ctx, ask);
    return rows_collect(&reply, target->place, target->capacity, target->bytes);
}

bool night_join(const night_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    night_target target = {.place = place, .capacity = capacity, .bytes = bytes};
    return night_join_probed(ask, &target, NULL);
}
