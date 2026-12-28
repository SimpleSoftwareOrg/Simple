#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum {
    NIGHT_LEAD_EVENTS_MAX = 8,
    NIGHT_LEAD_NONE = UINT8_MAX,
    NIGHT_LEAD_DAY_MINUTES = 1440,
    NIGHT_LEAD_HOUR_MINUTES = 60,
    NIGHT_LEAD_TEN = 10,
    NIGHT_LEAD_END_BYTES = 8,
    NIGHT_LEAD_PRIO_NONE = 0,
    NIGHT_LEAD_PRIO_EXTRA = 1,
    NIGHT_LEAD_PRIO_OVER = 2,
    NIGHT_LEAD_PRIO_BEFORE = 3,
    NIGHT_LEAD_PRIO_RUNNING = 4
};

typedef struct night_lead_slot {
    rows_place place;
    bool is_running;
    bool is_over;
    bool is_off;
    uint8_t reserved;
} night_lead_slot;

typedef struct night_lead_state {
    night_lead_slot slots[NIGHT_LEAD_EVENTS_MAX];
    rows_data events;
    rows_place shift_place;
    uint32_t shown;
    uint32_t more;
    uint32_t over;
    uint32_t lead_index;
    uint32_t shift_event;
    uint8_t shift_state;
    uint8_t shift_prio;
    bool extra_running;
    bool shift_cut_off;
    bool earlier_seen;
    bool shift_has_row;
    bool shift_off;
    uint8_t reserved;
} night_lead_state;

typedef struct night_lead_bufs {
    char name_digits[ROWS_DIGITS_BYTES];
    char time_digits[ROWS_DIGITS_BYTES];
    char work_digits[ROWS_DIGITS_BYTES];
    char other_digits[ROWS_DIGITS_BYTES];
    char end_text[NIGHT_LEAD_END_BYTES];
} night_lead_bufs;

bool night_lead_is_calm_same(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr("No event on this night."));
}

static void night_lead_add_more(night_lead_state *state, uint64_t extra) {
    uint64_t total = (uint64_t)state->more + extra;
    state->more = total > UINT32_MAX ? UINT32_MAX : (total & UINT32_MAX);
}

static bool night_lead_running_state(core_str_t state) {
    return core_str_eq(state, core_str_from_cstr("open")) || core_str_eq(state, core_str_from_cstr("sold_out"));
}

static bool night_lead_running_ok(const night_ctx *ctx, rows_place place, int64_t *end_out) {
    char digits[ROWS_DIGITS_BYTES];
    night_slot slot = {ctx->running, place};
    int64_t shown = 0;
    int64_t night = 0;
    if (!ctx->cal_has_night || !night_read_parse_i64(ctx->cal_night, &shown)) return false;
    if (!night_lead_running_state(night_read_cell(ctx, slot, "state", digits))) return false;
    if (!night_read_parse_i64(night_read_cell(ctx, slot, "night", digits), &night) || night >= shown) return false;
    if (night_read_cell(ctx, slot, "event", digits).len == 0) return false;
    if (night_read_cell(ctx, slot, "title", digits).len == 0) return false;
    return night_read_parse_i64(night_read_cell(ctx, slot, "end", digits), end_out) &&
           *end_out >= 0 && *end_out < NIGHT_LEAD_DAY_MINUTES;
}

static size_t night_lead_clock(int64_t minutes, char output[NIGHT_LEAD_END_BYTES]) {
    core_buf_t target;
    uint64_t hour = 0;
    uint64_t mins = 0;
    if (minutes < 0 || minutes >= NIGHT_LEAD_DAY_MINUTES) return 0;
    if (!core_buf_init(&target, output, NIGHT_LEAD_END_BYTES)) return 0;
    hour = (uint64_t)minutes / NIGHT_LEAD_HOUR_MINUTES;
    mins = (uint64_t)minutes % NIGHT_LEAD_HOUR_MINUTES;
    if (hour < NIGHT_LEAD_TEN) core_buf_put_char(&target, '0');
    core_buf_put_u64(&target, hour);
    core_buf_put_char(&target, ':');
    if (mins < NIGHT_LEAD_TEN) core_buf_put_char(&target, '0');
    core_buf_put_u64(&target, mins);
    return core_buf_len(&target);
}

static size_t night_lead_last_comma(core_str_t body) {
    size_t offset = body.len;
    while (offset >= 2u) {
        offset -= 1u;
        if (body.ptr[offset - 1u] == ',' && body.ptr[offset] == ' ') return offset - 1u;
    }
    return body.len;
}

static void night_lead_parse_work(core_str_t work, lead_shift *shift) {
    core_str_t head = core_str_from_cstr("You work: ");
    core_str_t body = core_str_starts_with(work, head)
                          ? (core_str_t){work.ptr + head.len, work.len - head.len}
                          : work;
    size_t comma = night_lead_last_comma(body);
    core_str_t from = {NULL, 0};
    core_str_t until = {NULL, 0};
    if (comma < body.len &&
        core_str_split_once((core_str_t){body.ptr + comma + 2u, body.len - comma - 2u},
                            core_str_from_cstr(" to "), &from, &until)) {
        shift->place = (core_str_t){body.ptr, comma};
        shift->from = from;
        shift->until = until;
        return;
    }
    shift->place = body;
}

static core_str_t night_lead_slot_cell(const night_ctx *ctx, const night_lead_state *state,
                                       uint32_t slot, char digits[ROWS_DIGITS_BYTES]) {
    const night_lead_slot *item = &state->slots[slot];
    const rows_data *data = item->is_running ? ctx->running : &state->events;
    return night_read_cell(ctx, (night_slot){data, item->place}, item->is_running ? "event" : "id", digits);
}

static void night_lead_scan_running(const night_ctx *ctx, night_lead_state *state) {
    rows_place place = {0};
    if (ctx->running_state != NIGHT_READ || ctx->running == NULL || !ctx->cal_has_night) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(ctx->running, &place); index++) {
        int64_t end_minutes = 0;
        if (!night_lead_running_ok(ctx, place, &end_minutes)) continue;
        if (state->shown < NIGHT_LEAD_EVENTS_MAX) {
            state->slots[state->shown] = (night_lead_slot){.place = place, .is_running = true};
            state->shown += 1u;
        } else {
            state->extra_running = true;
            night_lead_add_more(state, 1u);
        }
    }
}

static void night_lead_scan_night(const night_ctx *ctx, night_lead_state *state) {
    rows_place place = {0};
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &state->events)) {
        return;
    }
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&state->events, &place); index++) {
        bool is_over = false;
        if (!night_join_bit(ctx->event_first_bits, index)) continue;
        is_over = night_read_event_is_over(ctx, (night_slot){&state->events, place});
        bool is_off = !night_read_takes_place(ctx, (night_slot){&state->events, place});
        if (is_over && !is_off) state->over += 1u;
        if (state->shown < NIGHT_LEAD_EVENTS_MAX) {
            state->slots[state->shown] = (night_lead_slot){.place = place, .is_over = is_over, .is_off = is_off};
            state->shown += 1u;
        } else if (!is_over && !is_off) {
            night_lead_add_more(state, 1u);
        }
    }
}

static uint32_t night_lead_match(const night_ctx *ctx, const night_lead_state *state,
                                 core_str_t event_id, bool want_running) {
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < state->shown; index++) {
        if (state->slots[index].is_running != want_running) continue;
        if (core_str_eq(night_lead_slot_cell(ctx, state, index, digits), event_id)) return index;
    }
    return NIGHT_LEAD_NONE;
}

static void night_lead_update_shift(night_lead_state *state, uint8_t prio, uint32_t event_idx, rows_place place) {
    if (prio <= state->shift_prio) return;
    state->shift_prio = prio;
    state->shift_state = prio == NIGHT_LEAD_PRIO_RUNNING ? LEAD_SHIFT_RUNNING : LEAD_SHIFT_BEFORE;
    state->shift_event = event_idx;
    state->shift_place = place;
    state->shift_has_row = true;
}

static void night_lead_consider_night(const night_ctx *ctx, night_lead_state *state,
                                      core_str_t event_id, rows_place place) {
    uint32_t matched = night_lead_match(ctx, state, event_id, false);
    if (matched != NIGHT_LEAD_NONE && state->slots[matched].is_off) {
        state->shift_off = true;
    } else if (matched != NIGHT_LEAD_NONE) {
        uint8_t prio = state->slots[matched].is_over ? NIGHT_LEAD_PRIO_OVER : NIGHT_LEAD_PRIO_BEFORE;
        night_lead_update_shift(state, prio, matched, place);
    } else {
        night_lead_update_shift(state, NIGHT_LEAD_PRIO_EXTRA, NIGHT_LEAD_NONE, place);
    }
}

static void night_lead_consider_shift(const night_ctx *ctx, night_lead_state *state,
                                      uint32_t index, rows_place place) {
    uint64_t gone = ctx->shift_missing_bits | ctx->shift_undated_bits | ctx->shift_running_bits;
    char digits[ROWS_DIGITS_BYTES];
    core_str_t event_id;
    uint32_t matched = NIGHT_LEAD_NONE;
    if (night_join_bit(gone, index)) return;
    event_id = night_read_cell(ctx, (night_slot){&ctx->shift_data, place}, "event", digits);
    matched = night_lead_match(ctx, state, event_id, true);
    if (matched != NIGHT_LEAD_NONE) {
        night_lead_update_shift(state, NIGHT_LEAD_PRIO_RUNNING, matched, place);
        return;
    }
    if (!night_join_bit(ctx->shift_here_bits, index)) return;
    night_lead_consider_night(ctx, state, event_id, place);
}

static bool night_lead_is_earlier(const night_ctx *ctx, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t shown = 0;
    int64_t night = 0;
    if (!ctx->cal_has_night || !night_read_parse_i64(ctx->cal_night, &shown)) return false;
    return night_read_parse_i64(night_read_cell(ctx, (night_slot){&ctx->shift_data, place}, "night", digits), &night) &&
           night < shown;
}

static void night_lead_finish_shift(const night_ctx *ctx, night_lead_state *state) {
    uint64_t trouble = ctx->shift_missing_bits | ctx->shift_undated_bits |
                       ctx->shift_running_bits | ctx->shift_orphan_bits;
    if (state->shift_prio > NIGHT_LEAD_PRIO_NONE) return;
    if (state->shift_cut_off || trouble != 0u || state->extra_running || state->shift_off) state->shift_state = LEAD_SHIFT_UNKNOWN;
    else if (ctx->running_state == NIGHT_FAILED && state->earlier_seen) state->shift_state = LEAD_SHIFT_UNKNOWN;
    else state->shift_state = LEAD_SHIFT_NONE;
}

static void night_lead_scan_shifts(const night_ctx *ctx, night_lead_state *state) {
    rows_place place = {0};
    rows_place root = {0};
    uint32_t index = 0;
    state->shift_state = LEAD_SHIFT_UNKNOWN;
    state->shift_event = NIGHT_LEAD_NONE;
    if (ctx->cal_state != NIGHT_READ || ctx->shift_state != NIGHT_READ) return;
    root = (rows_place){.start = 0, .end = ctx->shift_data.bytes};
    state->shift_cut_off = rows_data_rest(&ctx->shift_data, root, VIEW_SHIFTS_SHAPE_MINE) > 0u;
    for (index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        if (!night_join_bit(ctx->shift_first_bits, index)) continue;
        if (night_lead_is_earlier(ctx, place)) state->earlier_seen = true;
        night_lead_consider_shift(ctx, state, index, place);
    }
    if (index == NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place)) state->shift_cut_off = true;
    night_lead_finish_shift(ctx, state);
}

static bool night_lead_may_lead(const night_lead_slot *item) {
    return !item->is_over && !item->is_off;
}

static uint32_t night_lead_first_open(const night_lead_state *state) {
    for (uint32_t index = 0; index < state->shown; index++) {
        if (night_lead_may_lead(&state->slots[index])) return index;
    }
    return NIGHT_LEAD_NONE;
}

static void night_lead_pick(night_lead_state *state) {
    if (state->shift_event < state->shown && state->slots[state->shift_event].is_running) {
        state->lead_index = state->shift_event;
    } else if (state->shown > 0u && state->slots[0].is_running) {
        state->lead_index = 0u;
    } else {
        state->lead_index = night_lead_first_open(state);
    }
    if (state->lead_index >= state->shown) return;
    for (uint32_t index = 0; index < state->shown; index++) {
        if (index != state->lead_index && night_lead_may_lead(&state->slots[index])) night_lead_add_more(state, 1u);
    }
}

static void night_lead_fill_event(const night_ctx *ctx, const night_lead_state *state,
                                  lead_event *event, night_lead_bufs *bufs) {
    const night_lead_slot *item = &state->slots[state->lead_index];
    const rows_data *data = item->is_running ? ctx->running : &state->events;
    event->name = night_read_cell(ctx, (night_slot){data, item->place}, "title", bufs->name_digits);
    event->is_running = item->is_running;
    if (item->is_running) {
        char digits[ROWS_DIGITS_BYTES];
        int64_t end_minutes = 0;
        (void)night_read_parse_i64(night_read_cell(ctx, (night_slot){data, item->place}, "end", digits), &end_minutes);
        event->until = (core_str_t){bufs->end_text, night_lead_clock(end_minutes, bufs->end_text)};
        return;
    }
    (void)core_str_split_once(night_read_cell(ctx, (night_slot){data, item->place}, "time_words", bufs->time_digits),
                              core_str_from_cstr(" to "), &event->from, &event->until);
}

static void night_lead_fill_shift(const night_ctx *ctx, const night_lead_state *state,
                                  lead_shift *shift, night_lead_bufs *bufs) {
    core_str_t work = night_read_cell(ctx, (night_slot){&ctx->shift_data, state->shift_place},
                                      "work_words", bufs->work_digits);
    night_lead_parse_work(work, shift);
    if (state->shift_event < state->shown && state->shift_event != state->lead_index) {
        const night_lead_slot *other = &state->slots[state->shift_event];
        const rows_data *data = other->is_running ? ctx->running : &state->events;
        shift->other = night_read_cell(ctx, (night_slot){data, other->place}, "title", bufs->other_digits);
    }
}

static bool night_lead_shows_today(const night_ctx *ctx) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t day = night_read_cell(ctx, (night_slot){&ctx->cal_data, ctx->cal_root}, "day_words", digits);
    return core_str_starts_with(day, core_str_from_cstr("Today, "));
}

static void night_lead_fill_skip(const night_ctx *ctx, const night_lead_state *state, night_lead_skip *skip) {
    *skip = (night_lead_skip){.active = true};
    skip->omit_calm = ctx->cal_state == NIGHT_READ && state->shown == 0u;
    skip->omit_said = skip->omit_calm && night_lead_shows_today(ctx);
    if (state->lead_index < state->shown) {
        skip->event_id = night_lead_slot_cell(ctx, state, state->lead_index, skip->event_id_buf);
        skip->has_event = skip->event_id.len > 0;
        skip->event_running = state->slots[state->lead_index].is_running;
        skip->omit_next = skip->event_running && night_lead_shows_today(ctx);
    }
    if (state->shift_has_row && state->shift_event < state->shown) {
        skip->shift_id = night_read_cell(ctx, (night_slot){&ctx->shift_data, state->shift_place},
                                         "id", skip->shift_id_buf);
        skip->has_shift = skip->shift_id.len > 0;
    }
}

static core_str_t night_lead_link(const night_ctx *ctx, const night_lead_state *state,
                                  char place[24]) {
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    int64_t night = 0;
    if (state->lead_index >= state->shown || !ctx->cal_has_night || ctx->event_first_bits == 0) return (core_str_t){NULL, 0};
    if (!night_read_parse_i64(ctx->cal_night, &night)) return (core_str_t){NULL, 0};
    if (!core_buf_init(&out, place, 24)) return (core_str_t){NULL, 0};
    core_buf_put_str(&out, core_str_from_cstr("night:"));
    core_buf_put_str(&out, (core_str_t){date, words_date_text(night, date, sizeof date)});
    return core_buf_str(&out);
}

static bool night_lead_run(rows *builder, const night_ctx *ctx, const night_lead_state *state, lead_facts *facts) {
    night_lead_bufs bufs = {0};
    char link_buf[24];
    *facts = (lead_facts){.more = state->more, .over = state->over, .events_known = ctx->cal_state == NIGHT_READ};
    facts->shift.state = state->shift_state;
    if (state->lead_index < state->shown) night_lead_fill_event(ctx, state, &facts->event, &bufs);
    if (state->shift_has_row) night_lead_fill_shift(ctx, state, &facts->shift, &bufs);
    bool none = ctx->cal_state == NIGHT_READ && state->lead_index >= state->shown && state->over == 0u;
    return night_emit_lead_row(builder, facts, night_lead_link(ctx, state, link_buf), none ? ctx : NULL);
}

static bool night_lead_takes_place(const venue_calendar_entry *entry) {
    return entry->core.status == VENUE_CALENDAR_STATUS_PUBLISHED || entry->core.status == VENUE_CALENDAR_STATUS_COMPLETED;
}

static bool night_lead_title_is(const venue_calendar_entry *entry, int64_t now_utc, bool want_running) {
    int32_t today = words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t night = words_shown_day(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (entry->core.end_utc <= now_utc || !night_lead_takes_place(entry)) return false;
    if (!want_running) return night == today;
    return entry->core.status == VENUE_CALENDAR_STATUS_PUBLISHED && night < today && entry->core.start_utc <= now_utc;
}

const venue_calendar_entry *night_title_pick(const venue_calendar_entry *const *events, size_t count, int64_t now_utc) {
    for (size_t index = 0; index < count; index++) {
        if (night_lead_title_is(events[index], now_utc, true)) return events[index];
    }
    for (size_t index = 0; index < count; index++) {
        if (night_lead_title_is(events[index], now_utc, false)) return events[index];
    }
    return NULL;
}

void night_lead_emit(rows *builder, const night_ctx *ctx, lead_facts *facts, night_lead_skip *skip) {
    night_lead_state state = {0};
    *skip = (night_lead_skip){0};
    if (ctx->cal_state == NIGHT_READ) {
        night_lead_scan_running(ctx, &state);
        night_lead_scan_night(ctx, &state);
        night_lead_add_more(&state, ctx->cal_rest);
    }
    night_lead_scan_shifts(ctx, &state);
    night_lead_pick(&state);
    if (night_lead_run(builder, ctx, &state, facts)) night_lead_fill_skip(ctx, &state, skip);
}
