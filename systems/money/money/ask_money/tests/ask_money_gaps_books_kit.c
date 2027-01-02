#include "systems/money/money/ask_money/tests/ask_money_gaps_books_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_money/tests/ask_money_gaps_view_kit.h"

costs_book book_state;
money_venue_venue book_venue;
money_sales_shared_sales book_sales;
costs_month_scratch book_scratch;
costs_gaps book_gaps;
costs_month book_month;
costs_ask_plan book_plan;
static money_venue_shifts_shift book_shifts[MONEY_VENUE_PER_EVENT];
static _Alignas(16) unsigned char book_arena[ASK_MONEY_ARENA_BYTES];
char book_text[ASK_MONEY_TEXT_BYTES + 1];

static uint64_t rng_next(uint64_t *state) {
    *state += UINT64_C(0x9E3779B97F4A7C15);
    return core_mix64(*state);
}

static uint32_t rng_u32(uint64_t *state, uint32_t limit) {
    return core_at_most_u32(rng_next(state) % limit, limit);
}

static int32_t bound_i32(uint64_t value, uint32_t limit) {
    return core_clamp_i32(core_at_most_u32(value, limit));
}

static void put_id(uint8_t out[MONEY_COSTS_ID_BYTES], uint8_t tag) {
    memset(out, 0, MONEY_COSTS_ID_BYTES);
    out[0] = tag;
}

static void reset_book(void) {
    memset(&book_state, 0, sizeof book_state);
    memset(&book_venue, 0, sizeof book_venue);
    memset(&book_sales, 0, sizeof book_sales);
}

static uint32_t add_line(uint8_t how, uint32_t index) {
    costs_line *line = &book_state.line[book_state.n_lines];
    core_buf_t name_buf;
    book_state.n_lines++;
    book_state.last_fact++;
    line->fact = book_state.last_fact;
    line->how = how;
    line->result = MONEY_COSTS_IS_COST;
    line->added_day = BOOK_DEC;
    CORE_BUF_START(&name_buf, line->name);
    core_buf_put_str(&name_buf, core_str_from_cstr("Line"));
    core_buf_put_u64(&name_buf, index + 1u);
    line->name_bytes = core_at_most_u16(core_buf_len(&name_buf), MONEY_COSTS_NAME_MAX);
    return book_state.n_lines;
}

static void draw_rate_days(money_costs_rate_set *rate, uint64_t draw) {
    uint8_t days = core_at_most_u8((draw & 127u) | ((draw & 256u) != 0u ? 127u : 0u), 127u);
    int64_t amount = (int64_t)((draw >> 16) % 200u) * 250;
    if ((draw >> 36) % 9u == 0u) {
        rate->state = MONEY_COSTS_RATE_IS_ENDED;
    } else {
        rate->state = MONEY_COSTS_RATE_IS_SET;
        if ((draw >> 40) % 4u == 0u) rate->none_days = days;
        else rate->amount_days = days;
    }
    for (uint32_t weekday = 0; weekday < MONEY_COSTS_WEEKDAYS; weekday++) {
        if ((rate->amount_days & (1u << weekday)) != 0u) rate->amounts[weekday] = amount;
    }
}

static void add_rate(uint64_t *rng, uint32_t line) {
    money_costs_rate_set *rate = &book_state.rate[book_state.n_rates].said;
    uint64_t draw = rng_next(rng);
    uint16_t vats[4] = {0u, 700u, 1900u, 2000u};
    book_state.n_rates++;
    book_state.last_fact++;
    rate->fact = book_state.last_fact;
    rate->line = line;
    rate->since_day = BOOK_DEC + bound_i32((draw >> 9) % 62u, 61u);
    rate->vat = vats[(draw >> 32) & 3u];
    rate->paid = core_at_most_u8((draw >> 34) % 3u, 2u);
    draw_rate_days(rate, draw);
    if ((draw >> 44) % 3u != 0u) put_id(rate->series, core_at_most_u8(((draw >> 46) % 2u) + 1u, 2u));
}

static void add_usual(uint64_t *rng, uint32_t line) {
    money_costs_usual_set *usual = &book_state.usual[book_state.n_usual];
    uint64_t draw = rng_next(rng);
    book_state.n_usual++;
    book_state.last_fact++;
    usual->fact = book_state.last_fact;
    usual->line = line;
    usual->since_day = BOOK_DEC + bound_i32(draw % 62u, 61u);
    usual->days = core_at_most_u8(((draw >> 8) & 127u) | (((draw >> 15) & 1u) != 0u ? 127u : 0u), 127u);
    usual->number = ((draw >> 16) % 6u == 0u) ? 0u : core_at_most_u32(((draw >> 20) % 20u) + 1u, 20u);
    usual->state = MONEY_COSTS_USUAL_IS_SET;
    if ((draw >> 28) % 3u != 0u) put_id(usual->series, core_at_most_u8(((draw >> 30) % 2u) + 1u, 2u));
}

static void add_event(uint64_t *rng, uint8_t tag) {
    money_venue_event *event = &book_venue.calendar.events[book_venue.calendar.n_events];
    uint64_t draw = rng_next(rng);
    int32_t day = BOOK_JAN + bound_i32(draw % 31u, 30u);
    book_venue.calendar.n_events++;
    event->used = 1;
    event->core.brand = 1;
    event->core.status = ((draw >> 16) % 5u == 0u) ? BOOK_CANCELLED : 0;
    put_id(event->core.event_id, tag);
    put_id(event->series, core_at_most_u8(((draw >> 8) % 2u) + 1u, 2u));
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + BOOK_EVENING_S;
    event->core.end_utc = event->core.start_utc + BOOK_LENGTH_S;
}

__attribute__((noinline)) void gaps_books_build_book(uint64_t seed) {
    static const uint8_t hows[4] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT,
                                    MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_PER_PERSON_EVENT};
    uint64_t rng = seed;
    uint32_t n_lines = rng_u32(&rng, 3u) + 1u;
    uint32_t n_events = rng_u32(&rng, 5u) + 1u;
    reset_book();
    for (uint32_t idx = 0; idx < n_lines; idx++) {
        uint32_t how_idx = rng_u32(&rng, 4u);
        uint32_t line = add_line(hows[how_idx], idx);
        uint32_t n_rates = rng_u32(&rng, 6u);
        uint32_t n_usual = rng_u32(&rng, 6u);
        for (uint32_t step = 0; step < n_rates; step++) add_rate(&rng, line);
        for (uint32_t step = 0; step < n_usual; step++) add_usual(&rng, line);
    }
    for (uint32_t idx = 0; idx < n_events; idx++) add_event(&rng, core_at_most_u8(idx + 1u, UINT8_MAX));
}

bool gaps_books_call_fill(uint16_t tool, const char *json) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    costs_ask_in input;
    CORE_ARENA_START(&arena, book_arena);
    CORE_BUF_START(&text, book_text);
    memset(&book_plan, 0, sizeof book_plan);
    memset(book_text, 0, sizeof book_text);
    if (!args_open(&reader, &arena, core_str_from_cstr(json), &text)) return false;
    input = (costs_ask_in){.reader = &reader, .book = &book_state, .venue = &book_venue, .sales = &book_sales,
                           .shifts = book_shifts, .person = 1, .today = BOOK_FEB, .tool = tool};
    costs_fill_plan_tool(&input, &book_plan);
    book_text[core_buf_len(&text)] = '\0';
    return !args_failing(&reader);
}

void gaps_books_reckon_month(void) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_month_reckon(&input, &book_scratch, &book_month);
}

void gaps_books_find_gaps(void) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_gaps_find(&input, &book_scratch, &book_gaps);
}

__attribute__((noinline)) bool gaps_books_says_each(const char *amount) {
    char several[48];
    char single[48];
    if (snprintf(several, sizeof several, " %s EUR each, ", amount) <= 0) return false;
    if (snprintf(single, sizeof single, " %s EUR, VAT ", amount) <= 0) return false;
    return strstr(book_text, several) != NULL || strstr(book_text, single) != NULL;
}

static void add_fixed_rate(uint32_t line, int32_t since, uint16_t vat, uint8_t estimated) {
    money_costs_rate_set *rate = &book_state.rate[book_state.n_rates].said;
    book_state.n_rates++;
    book_state.last_fact++;
    rate->fact = book_state.last_fact;
    rate->line = line;
    rate->since_day = since;
    rate->vat = vat;
    rate->paid = MONEY_COSTS_PAID_BANK;
    rate->state = MONEY_COSTS_RATE_IS_SET;
    rate->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    rate->estimated = estimated;
    for (uint32_t weekday = 0; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate->amounts[weekday] = 1500;
}

static void add_fixed_usual(uint32_t line, int32_t since, uint32_t number) {
    money_costs_usual_set *usual = &book_state.usual[book_state.n_usual];
    book_state.n_usual++;
    book_state.last_fact++;
    usual->fact = book_state.last_fact;
    usual->line = line;
    usual->since_day = since;
    usual->days = MONEY_COSTS_WEEKDAYS_ALL;
    usual->number = number;
    usual->state = MONEY_COSTS_USUAL_IS_SET;
}

static void add_position(uint32_t line, uint8_t position) {
    costs_position *pos = &book_state.position[book_state.n_positions];
    book_state.n_positions++;
    book_state.last_fact++;
    pos->fact = book_state.last_fact;
    pos->line = line;
    pos->since_day = BOOK_DEC;
    pos->position = position;
    pos->state = MONEY_COSTS_POSITION_IS_SET;
}

static void add_day_event(int32_t day, uint8_t tag) {
    money_venue_event *event = &book_venue.calendar.events[book_venue.calendar.n_events];
    book_venue.calendar.n_events++;
    event->used = 1;
    event->core.brand = 1;
    put_id(event->core.event_id, tag);
    put_id(event->series, 1u);
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + BOOK_EVENING_S;
    event->core.end_utc = event->core.start_utc + BOOK_LENGTH_S;
}

static void add_answerable_lines(uint64_t *rng, bool heavy_crew) {
    static const uint8_t hows[4] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT,
                                    MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_PER_PERSON_EVENT};
    static const uint16_t vats[4] = {0u, 700u, 1900u, 2000u};
    uint32_t count = 8u;
    if (!heavy_crew) count = rng_u32(rng, 4u) + 1u;
    for (uint32_t idx = 0; idx < count; idx++) {
        uint64_t draw = rng_next(rng);
        uint32_t line = add_line(hows[draw % 4u], idx);
        int32_t since = (heavy_crew || (draw & 16u) != 0u || (draw & 4u) != 0u) ? BOOK_DEC : BOOK_JAN + bound_i32((draw >> 3) % 28u, 27u);
        add_fixed_rate(line, since, vats[(draw >> 8) & 3u], 0u);
        if (heavy_crew || (draw & 16u) != 0u) add_position(line, core_at_most_u8((idx % 8u) + 1u, 8u));
        else if ((draw & 32u) != 0u) add_fixed_usual(line, BOOK_JAN + bound_i32((draw >> 10) % 28u, 27u), 4u);
    }
    uint64_t bill_draw = rng_next(rng);
    if ((bill_draw & 1u) != 0u) {
        uint32_t bill = add_line(MONEY_COSTS_PER_MONTH, count);
        add_fixed_rate(bill, BOOK_DEC, 1900u, 1u);
    }
}

__attribute__((noinline)) void gaps_books_build_answerable_book(uint64_t seed) {
    uint64_t rng = seed + UINT64_C(0x55555555);
    bool heavy_crew = (seed % 20u) == 0u;
    uint32_t nights = 12u;
    uint8_t tag = 1u;
    if (!heavy_crew) nights = rng_u32(&rng, 27u) + 5u;
    reset_book();
    add_answerable_lines(&rng, heavy_crew);
    for (uint32_t off = 0; off < nights; off++) {
        uint32_t per_night = rng_u32(&rng, 2u) + 1u;
        for (uint32_t event = 0; event < per_night; event++) {
            add_day_event(BOOK_JAN + bound_i32(off, 31u), tag);
            tag++;
        }
    }
}

static bool store_gap_entries(void) {
    if (book_plan.count == 0u || book_plan.count > COSTS_ASK_FILL_MAX) return false;
    if (book_state.n_entries + book_plan.count > COSTS_ENTRIES_CAP) return false;
    for (uint32_t idx = 0; idx < book_plan.count; idx++) {
        book_state.entry[book_state.n_entries].said = book_plan.entries[idx];
        book_state.n_entries++;
    }
    return true;
}

static bool look_gap_answer(char *req, size_t req_cap, const char *key, const char *body) {
    if (snprintf(req, req_cap, "{\"month\":\"2027-01\",\"gap\":\"%s\",%s}", key, body) <= 0) return false;
    if (!gaps_books_call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_READ) return false;
    return book_plan.look.stands;
}

static bool try_gap_answer(const char *key, const char *body) {
    static char req[1024];
    if (!look_gap_answer(req, sizeof req, key, body)) return false;
    if (snprintf(req, sizeof req,
                 "{\"month\":\"2027-01\",\"gap\":\"%s\",%s,\"confirm\":true,\"seen\":%lld}",
                 key, body, (long long)book_plan.look.seen) <= 0) return false;
    if (!gaps_books_call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_CHANGED) return false;
    return store_gap_entries();
}

bool gaps_books_answer_via_view(bool use_usual, char key_out[COSTS_GAP_KEY_BYTES]) {
    static gaps_view_answer ans;
    gaps_view_scene scene = {.book = &book_state, .venue = &book_venue, .month = &book_month,
                             .gaps = &book_gaps, .first = BOOK_JAN};
    if (!gaps_view_build_answer(&scene, use_usual, &ans) || !ans.has_question) return false;
    memcpy(key_out, ans.key, COSTS_GAP_KEY_BYTES);
    return try_gap_answer(ans.key, ans.body);
}
