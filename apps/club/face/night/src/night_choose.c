#include "apps/club/face/night/src/night_internal.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

static void choose_add_more(night_lead *lead, uint64_t extra) {
    uint64_t total = (uint64_t)lead->more + extra;
    lead->more = total > UINT32_MAX ? UINT32_MAX : (total & UINT32_MAX);
}

night_slot night_lead_event(const night_ctx *ctx, const night_lead *lead, uint32_t index) {
    const night_lead_slot *event = &lead->slots[index];
    return (night_slot){event->is_running ? ctx->running : &ctx->events, event->place};
}

static void choose_scan_running(const night_ctx *ctx, night_lead *lead) {
    rows_place place = {0};
    if (ctx->running_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(ctx->running, &place); index++) {
        if (!night_read_runs_from_before(ctx, (night_slot){ctx->running, place})) continue;
        if (lead->shown < NIGHT_LEAD_EVENTS_MAX) {
            lead->slots[lead->shown] = (night_lead_slot){.place = place, .is_running = true};
            lead->shown++;
            continue;
        }
        lead->extra_running = true;
        choose_add_more(lead, 1u);
    }
}

static void choose_scan_event(const night_ctx *ctx, night_lead *lead, rows_place place) {
    night_slot slot = {&ctx->events, place};
    bool is_over = night_read_is(ctx, slot, "over", "1");
    bool is_off = !night_read_takes_place(ctx, slot);
    if (is_over && !is_off) lead->over += 1u;
    if (!lead->has_cancelled && night_read_is(ctx, slot, "state", "cancelled")) {
        lead->cancelled_place = place;
        lead->has_cancelled = true;
    }
    if (lead->shown < NIGHT_LEAD_EVENTS_MAX) {
        lead->slots[lead->shown] = (night_lead_slot){.place = place, .is_over = is_over, .is_off = is_off};
        lead->shown++;
    } else if (!is_over && !is_off) {
        choose_add_more(lead, 1u);
    }
}

static void choose_scan_events(const night_ctx *ctx, night_lead *lead) {
    rows_place place = {0};
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&ctx->events, &place); index++) {
        if (night_bit(ctx->event_first_bits, index)) choose_scan_event(ctx, lead, place);
    }
}

static uint32_t choose_match(const night_ctx *ctx, const night_lead *lead, core_str_t event_id, bool running) {
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < lead->shown; index++) {
        if (lead->slots[index].is_running != running) continue;
        if (core_str_eq(night_read_cell(ctx, night_lead_event(ctx, lead, index), "id", digits), event_id)) return index;
    }
    return NIGHT_LEAD_NONE;
}

static night_prio choose_rank(const night_lead *lead, uint32_t slot) {
    if (slot == NIGHT_LEAD_NONE) return NIGHT_PRIO_EXTRA;
    if (lead->slots[slot].is_running) return NIGHT_PRIO_RUNNING;
    if (lead->slots[slot].is_off) return NIGHT_PRIO_NONE;
    return lead->slots[slot].is_over ? NIGHT_PRIO_OVER : NIGHT_PRIO_BEFORE;
}

static bool choose_is_earlier(const night_ctx *ctx, night_slot shift) {
    int64_t night = 0;
    return ctx->has_night && night_read_number(ctx, shift, "night_day", &night) && night < ctx->night;
}

static void choose_weigh_shift(const night_ctx *ctx, night_lead *lead, uint32_t index, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    night_slot shift = {&ctx->shifts, place};
    lead->earlier_seen = lead->earlier_seen || choose_is_earlier(ctx, shift);
    if (night_bit(ctx->shift_missing_bits | ctx->shift_undated_bits | ctx->shift_running_bits, index)) return;
    core_str_t event_id = night_read_cell(ctx, shift, "event", digits);
    uint32_t slot = choose_match(ctx, lead, event_id, true);
    if (slot == NIGHT_LEAD_NONE) {
        if (!night_bit(ctx->shift_here_bits, index)) return;
        slot = choose_match(ctx, lead, event_id, false);
    }
    night_prio prio = choose_rank(lead, slot);
    if (prio == NIGHT_PRIO_NONE) lead->shift_off = true;
    if (prio <= lead->shift_prio) return;
    lead->shift_prio = prio;
    lead->shift_slot = slot;
    lead->shift_place = place;
}

static bool choose_shift_unknown(const night_ctx *ctx, const night_lead *lead) {
    if ((ctx->shift_missing_bits | ctx->shift_undated_bits | ctx->shift_running_bits | ctx->shift_orphan_bits) != 0u) return true;
    if (lead->extra_running || lead->shift_off) return true;
    return ctx->running_state == NIGHT_FAILED && lead->earlier_seen;
}

static void choose_shift(const night_ctx *ctx, night_lead *lead) {
    rows_place place = {0};
    uint32_t index = 0;
    lead->shift_unknown = true;
    if (ctx->calendar_state != NIGHT_READ || ctx->shifts_state != NIGHT_READ) return;
    for (; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shifts, &place); index++) {
        if (night_bit(ctx->shift_first_bits, index)) choose_weigh_shift(ctx, lead, index, place);
    }
    bool cut = rows_data_rest(&ctx->shifts, (rows_place){.start = 0, .end = ctx->shifts.bytes}, VIEW_SHIFTS_SHAPE_MINE) > 0u ||
               (index == NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shifts, &place));
    lead->shift_unknown = cut || choose_shift_unknown(ctx, lead);
}

static bool choose_may_lead(const night_lead_slot *slot) {
    return !slot->is_over && !slot->is_off;
}

static void choose_event(night_lead *lead) {
    bool works_running = lead->shift_slot < lead->shown && lead->slots[lead->shift_slot].is_running;
    if (works_running) lead->leading = lead->shift_slot;
    for (uint32_t index = 0; index < lead->shown; index++) {
        if (!choose_may_lead(&lead->slots[index])) continue;
        if (lead->leading == NIGHT_LEAD_NONE) lead->leading = index;
        if (index != lead->leading) choose_add_more(lead, 1u);
    }
}

void night_choose(const night_ctx *ctx, night_lead *lead) {
    char digits[ROWS_DIGITS_BYTES];
    if (ctx->calendar_state == NIGHT_READ) {
        choose_scan_running(ctx, lead);
        choose_scan_events(ctx, lead);
        choose_add_more(lead, ctx->rest);
    }
    choose_shift(ctx, lead);
    choose_event(lead);
    lead->has_next = ctx->calendar_state == NIGHT_READ && ctx->running_state == NIGHT_READ && lead->leading == NIGHT_LEAD_NONE &&
                     night_read_cell(ctx, (night_slot){&ctx->root_data, ctx->root}, "next_title", digits).len > 0;
}
