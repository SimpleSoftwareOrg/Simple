#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/parse.h"

enum { EVENTS_DECIMAL = 10 };

static const night_copy events_cells[] = {
    {.name = "id", .key = NIGHT_KEY_ROW},
    {.name = "title", .key = NIGHT_KEY_TITLE},
    {.name = "start_at", .key = NIGHT_KEY_START_AT, .number = true},
    {.name = "end_at", .key = NIGHT_KEY_END_AT, .number = true},
    {.name = "state", .key = NIGHT_KEY_STATE},
    {.name = "kind", .key = NIGHT_KEY_KIND},
    {.name = "series", .key = NIGHT_KEY_SERIES},
    {.name = "line_up", .key = NIGHT_KEY_LINE_UP},
    {.name = "line_up_more_count", .key = NIGHT_KEY_LINE_UP_MORE, .number = true},
    {.name = "about", .key = NIGHT_KEY_ABOUT},
    {.name = "dress", .key = NIGHT_KEY_DRESS},
};
static const night_cells events_cells_all = {events_cells, sizeof events_cells / sizeof *events_cells, {0}};

static const night_copy events_ticket_cells[] = {
    {.name = "id", .key = NIGHT_KEY_ROW},
    {.name = "name", .key = NIGHT_KEY_TITLE},
    {.name = "number_count", .key = NIGHT_KEY_NUMBER, .number = true},
    {.name = "for_two", .key = NIGHT_KEY_FOR_TWO, .number = true},
};
static const night_cells events_ticket_cells_all = {events_ticket_cells, sizeof events_ticket_cells / sizeof *events_ticket_cells, {0}};

static const night_copy events_mine_cells[] = {
    {.name = "position_name", .key = NIGHT_KEY_POSITION},
    {.name = "position_number", .key = NIGHT_KEY_POSITION_NUMBER, .number = true},
    {.name = "start_at", .key = NIGHT_KEY_START_AT, .number = true},
    {.name = "end_at", .key = NIGHT_KEY_END_AT, .number = true},
    {.name = "state", .key = NIGHT_KEY_STATE},
    {.name = "overlap", .key = NIGHT_KEY_OVERLAP, .number = true},
    {.name = "overlap_title", .key = NIGHT_KEY_OVERLAP_TITLE},
    {.name = "overlap_start_at", .key = NIGHT_KEY_OVERLAP_START_AT, .number = true},
    {.name = "overlap_end_at", .key = NIGHT_KEY_OVERLAP_END_AT, .number = true},
};
static const night_cells events_mine_cells_all = {events_mine_cells, sizeof events_mine_cells / sizeof *events_mine_cells, {0}};

typedef struct events_one {
    night_slot slot;
    int64_t night;
    const char *what;
    uint64_t shift_bits;
    bool first;
    bool leads;
    uint8_t reserved[6];
} events_one;

typedef struct events_pass {
    uint32_t count;
    bool over;
    bool coming;
    uint8_t reserved[2];
} events_pass;

static bool events_cents(core_str_t text, int64_t *cents) {
    int64_t total = 0;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '.') continue;
        int digit = core_parse_hex_nibble(text.ptr[index]);
        if (digit < 0 || digit >= EVENTS_DECIMAL || total > INT32_MAX) return false;
        total = total * EVENTS_DECIMAL + digit;
    }
    *cents = total;
    return text.len > 0;
}

static void events_put_tickets(rows *builder, const night_ctx *ctx, night_slot event) {
    char digits[ROWS_DIGITS_BYTES];
    rows_data tickets;
    rows_place place = {0};
    int64_t cents = 0;
    if (!rows_data_open(&tickets, event.data->tail + event.place.start, event.place.end - event.place.start, &night_from_ticket)) return;
    for (uint32_t index = 0; index < NIGHT_TICKET_ROWS_MAX && rows_data_next(&tickets, &place); index++) {
        night_slot slot = {&tickets, place};
        if (night_read_cell(ctx, slot, "id", digits).len == 0) continue;
        rows_begin(builder, NIGHT_SHAPE_TICKET);
        night_put_cells(builder, ctx, slot, &events_ticket_cells_all);
        if (events_cents(night_read_cell(ctx, slot, "price_cents", digits), &cents)) rows_cents_data(builder, NIGHT_KEY_PRICE, cents);
    }
}

static void events_put_mine(rows *builder, const night_ctx *ctx, const events_one *event, const night_lead *lead) {
    char digits[ROWS_DIGITS_BYTES];
    char wanted[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    core_str_t event_id = night_read_cell(ctx, event->slot, "id", wanted);
    if (ctx->shifts_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shifts, &place); index++) {
        night_slot slot = {&ctx->shifts, place};
        if (!night_bit(event->shift_bits, index)) continue;
        if (!core_str_eq(night_read_cell(ctx, slot, "event", digits), event_id)) continue;
        rows_begin(builder, NIGHT_SHAPE_MINE);
        rows_text_data(builder, NIGHT_KEY_ROW, night_read_cell(ctx, slot, "id", digits));
        night_put_cells(builder, ctx, slot, &events_mine_cells_all);
        night_put_switch(builder, NIGHT_KEY_LEADS, lead->shift_prio != NIGHT_PRIO_NONE && lead->shift_place.start == place.start);
    }
}

static void events_put_one(rows *builder, const night_ctx *ctx, const events_one *event, const night_lead *lead) {
    rows_begin(builder, NIGHT_SHAPE_EVENT);
    night_put_cells(builder, ctx, event->slot, &events_cells_all);
    night_put_word(builder, NIGHT_KEY_WHAT, event->what);
    night_put_switch(builder, NIGHT_KEY_FIRST, event->first);
    night_put_switch(builder, NIGHT_KEY_LEADS, event->leads);
    if (ctx->has_night) {
        night_put_day(builder, ctx, event->night);
        night_put_night_link(builder, NIGHT_KEY_TO_NIGHT, event->night);
    }
    events_put_tickets(builder, ctx, event->slot);
    events_put_mine(builder, ctx, event, lead);
}

static bool events_leads(const night_lead *lead, bool running, rows_place place) {
    if (lead->leading == NIGHT_LEAD_NONE) return false;
    const night_lead_slot *slot = &lead->slots[lead->leading];
    return slot->is_running == running && slot->place.start == place.start;
}

static uint32_t events_put_running(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    rows_place place = {0};
    uint32_t count = 0;
    if (ctx->running_state != NIGHT_READ) return 0;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(ctx->running, &place); index++) {
        events_one event = {.slot = {ctx->running, place}, .what = "running", .shift_bits = ctx->shift_first_bits, .first = count == 0};
        if (!night_read_runs_from_before(ctx, event.slot) || !night_read_number(ctx, event.slot, "night_day", &event.night)) continue;
        event.leads = events_leads(lead, true, place);
        events_put_one(builder, ctx, &event, lead);
        count++;
    }
    return count;
}

static void events_put_night(rows *builder, const night_ctx *ctx, const night_lead *lead, events_pass *pass) {
    rows_place place = {0};
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&ctx->events, &place); index++) {
        events_one event = {.slot = {&ctx->events, place}, .night = ctx->night, .shift_bits = ctx->shift_here_bits, .first = pass->count == 0};
        if (!night_bit(ctx->event_first_bits, index)) continue;
        bool over = night_read_is(ctx, event.slot, "over", "1");
        if (over ? !pass->over : !pass->coming) continue;
        event.what = over ? "over" : "coming";
        event.leads = events_leads(lead, false, place);
        events_put_one(builder, ctx, &event, lead);
        pass->count++;
    }
}

void night_events_put(rows *builder, const night_ctx *ctx, const night_lead *lead) {
    events_pass over = {.count = events_put_running(builder, ctx, lead), .over = true};
    if (!ctx->one_night) events_put_night(builder, ctx, lead, &over);
    events_pass coming = {.count = over.count, .over = ctx->one_night, .coming = true};
    events_put_night(builder, ctx, lead, &coming);
    rows_rest(builder, NIGHT_SHAPE_EVENT, ctx->rest);
}
