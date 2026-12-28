#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    NIGHT_NEXT_YEAR_BYTES = 4,
    NIGHT_NEXT_DAY_BYTES = 32
};

typedef struct night_lead_bufs {
    char name_digits[ROWS_DIGITS_BYTES];
    char time_digits[ROWS_DIGITS_BYTES];
    char work_digits[ROWS_DIGITS_BYTES];
    char other_digits[ROWS_DIGITS_BYTES];
    char cancel_digits[ROWS_DIGITS_BYTES];
    char day_text[NIGHT_LEAD_DAY_BYTES];
    char end_text[NIGHT_LEAD_END_BYTES];
} night_lead_bufs;

static void night_lead_put_year_diff(core_buf_t *out, const night_ctx *ctx, int64_t day) {
    char date[WORDS_DATE_BYTES];
    char today_date[WORDS_DATE_BYTES];
    int32_t today = 0;
    if (!ctx->has_lead_now) return;
    today = words_shown_day(ctx->lead_now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return;
    if (words_date_text(today, today_date, sizeof today_date) != WORDS_DATE_BYTES) return;
    if (memcmp(date, today_date, NIGHT_NEXT_YEAR_BYTES) == 0) return;
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, (core_str_t){date, NIGHT_NEXT_YEAR_BYTES});
}

size_t night_lead_long_day(const night_ctx *ctx, int64_t day, char place[NIGHT_NEXT_DAY_BYTES]) {
    core_buf_t out;
    char day_text[WORDS_LONG_DAY_BYTES];
    size_t day_len = 0;
    if (day < WORDS_FIRST_DAY || day > WORDS_LAST_DAY) return 0;
    if (!core_buf_init(&out, place, NIGHT_NEXT_DAY_BYTES)) return 0;
    day_len = words_long_day_text(day, day_text, sizeof day_text);
    if (day_len == 0) return 0;
    core_buf_put_str(&out, (core_str_t){day_text, day_len});
    night_lead_put_year_diff(&out, ctx, day);
    return core_buf_len(&out);
}

core_str_t night_lead_strip_since(core_str_t text) {
    core_str_t prefix = core_str_from_cstr("since ");
    if (core_str_starts_with(text, prefix)) {
        return (core_str_t){text.ptr + prefix.len, text.len - prefix.len};
    }
    return text;
}

static size_t night_lead_rfind_comma(core_str_t text) {
    size_t offset = text.len;
    while (offset >= 2u) {
        offset -= 1u;
        if (text.ptr[offset - 1u] == ',' && text.ptr[offset] == ' ') return offset - 1u;
    }
    return text.len;
}

static size_t night_lead_strip_near(core_str_t name) {
    core_str_t tomorrow = core_str_from_cstr(", Tomorrow");
    core_str_t today = core_str_from_cstr(", Today");
    if (name.len > tomorrow.len && memcmp(name.ptr + name.len - tomorrow.len, tomorrow.ptr, tomorrow.len) == 0) {
        return name.len - tomorrow.len;
    }
    if (name.len > today.len && memcmp(name.ptr + name.len - today.len, today.ptr, today.len) == 0) {
        return name.len - today.len;
    }
    return name.len;
}

bool night_lead_parse_calm(core_str_t text, core_str_t *name_out, core_str_t *day_out) {
    core_str_t prefix = core_str_from_cstr("No event on this night. Next: ");
    core_str_t body;
    size_t comma = 0;
    size_t name_len = 0;
    if (!core_str_starts_with(text, prefix) || text.len <= prefix.len + 1u) return false;
    if (text.ptr[text.len - 1u] != '.') return false;
    body = (core_str_t){text.ptr + prefix.len, text.len - prefix.len - 1u};
    comma = night_lead_rfind_comma(body);
    if (comma >= body.len || comma == 0 || comma + 2u >= body.len) return false;
    name_len = night_lead_strip_near((core_str_t){body.ptr, comma});
    if (name_len == 0) return false;
    *name_out = (core_str_t){body.ptr, name_len};
    *day_out = (core_str_t){body.ptr + comma + 2u, body.len - comma - 2u};
    return true;
}

bool night_lead_next_day_eq(int64_t day, core_str_t wanted) {
    char short_day[WORDS_DAY_BYTES];
    char date[WORDS_DATE_BYTES];
    size_t len = 0;
    if (day < WORDS_FIRST_DAY || day > WORDS_LAST_DAY) return false;
    len = words_day_text(day, short_day, sizeof short_day);
    if (len == 0) return false;
    if (core_str_eq((core_str_t){short_day, len}, wanted)) return true;
    if (wanted.len != len + 1u + NIGHT_NEXT_YEAR_BYTES) return false;
    if (wanted.ptr[len] != ' ' || memcmp(wanted.ptr, short_day, len) != 0) return false;
    if (words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return false;
    return memcmp(wanted.ptr + len + 1u, date, NIGHT_NEXT_YEAR_BYTES) == 0;
}

bool night_lead_find_calm_next(const night_ctx *ctx, core_str_t *name_out, core_str_t *day_out) {
    rows_data calm_data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (ctx->running_state != NIGHT_READ || ctx->running == NULL || !ctx->cal_has_night) return false;
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_calm_table, &calm_data)) return false;
    for (uint32_t index = 0; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(&calm_data, &place); index++) {
        core_str_t text = night_read_cell(ctx, (night_slot){&calm_data, place}, "text", digits);
        if (night_lead_parse_calm(text, name_out, day_out)) return true;
    }
    return false;
}

static bool night_lead_next_state_open(core_str_t state) {
    return core_str_eq(state, core_str_from_cstr("open")) || core_str_eq(state, core_str_from_cstr("sold_out"));
}

bool night_lead_match_next(const night_ctx *ctx, const night_lead_state *state, rows_place place, int64_t *night_out) {
    char digits[ROWS_DIGITS_BYTES];
    night_slot slot = {ctx->running, place};
    int64_t shown = 0;
    int64_t night = 0;
    if (!night_read_parse_i64(ctx->cal_night, &shown)) return false;
    if (!night_lead_next_state_open(night_read_cell(ctx, slot, "state", digits))) return false;
    if (!night_read_parse_i64(night_read_cell(ctx, slot, "night", digits), &night) || night <= shown) return false;
    if (!state->want_next) {
        *night_out = night;
        return true;
    }
    if (!night_lead_next_day_eq(night, state->want_next_day)) return false;
    if (!core_str_eq(night_read_cell(ctx, slot, "title", digits), state->want_next_name)) return false;
    *night_out = night;
    return true;
}

static void night_lead_fill_running(const night_ctx *ctx, night_slot slot, lead_event *event, night_lead_bufs *bufs) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t value = 0;
    event->is_earlier = true;
    event->from = night_lead_strip_since(night_read_cell(ctx, slot, "start", bufs->time_digits));
    (void)night_read_parse_i64(night_read_cell(ctx, slot, "end", digits), &value);
    event->until = (core_str_t){bufs->end_text, night_lead_clock(value, bufs->end_text)};
    if (night_read_parse_i64(night_read_cell(ctx, slot, "night", digits), &value)) {
        event->day_words = (core_str_t){bufs->day_text, night_lead_long_day(ctx, value, bufs->day_text)};
    }
}

static void night_lead_fill_event(const night_ctx *ctx, const night_lead_state *state,
                                  lead_event *event, night_lead_bufs *bufs) {
    const night_lead_slot *item = &state->slots[state->lead_index];
    night_slot slot = {item->is_running ? ctx->running : &state->events, item->place};
    int32_t shown_night = 0;
    event->name = night_read_cell(ctx, slot, "title", bufs->name_digits);
    event->is_running = item->is_running;
    if (item->is_running) {
        night_lead_fill_running(ctx, slot, event, bufs);
        return;
    }
    (void)core_str_split_once(night_read_cell(ctx, slot, "time_words", bufs->time_digits),
                              core_str_from_cstr(" to "), &event->from, &event->until);
    if (!ctx->cal_has_night || !night_read_parse_range(ctx->cal_night, WORDS_FIRST_DAY, WORDS_LAST_DAY, &shown_night)) return;
    event->day_words = (core_str_t){bufs->day_text, night_lead_long_day(ctx, shown_night, bufs->day_text)};
    if (ctx->has_lead_now && night_read_start_utc(ctx, slot, shown_night, &event->start_utc)) {
        event->now_utc = ctx->lead_now_utc;
        event->has_clock = true;
    }
}

static void night_lead_fill_days(lead_next *next, int64_t night, int64_t now_utc) {
    int64_t today = eutime_local_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (night < today || night > WORDS_LAST_DAY) return;
    next->in_days = (int32_t)(night - today);
    next->has_days = true;
}

static void night_lead_fill_next(const night_ctx *ctx, const night_lead_state *state,
                                 lead_next *next, night_lead_bufs *bufs) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t end_minutes = 0;
    night_slot slot = {ctx->running, state->next_place};
    next->name = night_read_cell(ctx, slot, "title", bufs->name_digits);
    next->from = night_lead_strip_since(night_read_cell(ctx, slot, "start", bufs->time_digits));
    if (night_read_parse_i64(night_read_cell(ctx, slot, "end", digits), &end_minutes) &&
        end_minutes >= 0 && end_minutes < NIGHT_LEAD_DAY_MINUTES) {
        next->until = (core_str_t){bufs->end_text, night_lead_clock(end_minutes, bufs->end_text)};
    }
    next->full_day = (core_str_t){bufs->day_text, night_lead_long_day(ctx, state->next_night, bufs->day_text)};
    next->has_full = next->full_day.len > 0 && next->name.len > 0;
    if (ctx->has_lead_now) night_lead_fill_days(next, state->next_night, ctx->lead_now_utc);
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

static bool night_lead_link_night(const night_ctx *ctx, const night_lead_state *state, int64_t *night) {
    char digits[ROWS_DIGITS_BYTES];
    if (state->lead_index >= state->shown) {
        *night = state->next_night;
        return state->has_next_row;
    }
    if (state->slots[state->lead_index].is_running) {
        night_slot slot = {ctx->running, state->slots[state->lead_index].place};
        return night_read_parse_i64(night_read_cell(ctx, slot, "night", digits), night);
    }
    return ctx->cal_has_night && ctx->event_first_bits != 0 && night_read_parse_i64(ctx->cal_night, night);
}

static core_str_t night_lead_link(const night_ctx *ctx, const night_lead_state *state,
                                  char place[24]) {
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    int64_t night = 0;
    if (!night_lead_link_night(ctx, state, &night) || !core_buf_init(&out, place, 24)) return (core_str_t){NULL, 0};
    core_buf_put_str(&out, core_str_from_cstr("night:"));
    core_buf_put_str(&out, (core_str_t){date, words_date_text(night, date, sizeof date)});
    return core_buf_str(&out);
}

bool night_lead_run_emit(rows *builder, const night_ctx *ctx, const night_lead_state *state, lead_facts *facts) {
    night_lead_bufs bufs = {0};
    char link_buf[24];
    bool none = ctx->cal_state == NIGHT_READ && state->lead_index >= state->shown && state->over == 0u;
    *facts = (lead_facts){.more = state->more, .over = state->over, .events_known = ctx->cal_state == NIGHT_READ};
    facts->shift.state = state->shift_state;
    if (state->lead_index < state->shown) {
        night_lead_fill_event(ctx, state, &facts->event, &bufs);
    } else if (state->has_next_row) {
        night_lead_fill_next(ctx, state, &facts->next, &bufs);
        if (none && state->has_cancelled && facts->next.has_full) {
            facts->cancelled_name = night_read_cell(ctx, (night_slot){&state->events, state->cancel_place},
                                                    "title", bufs.cancel_digits);
        }
    }
    if (state->shift_has_row) night_lead_fill_shift(ctx, state, &facts->shift, &bufs);
    return night_emit_lead_row(builder, facts, night_lead_link(ctx, state, link_buf), none ? ctx : NULL);
}
