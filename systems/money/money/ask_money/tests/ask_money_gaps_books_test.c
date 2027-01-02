#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/ask_money/tests/ask_money_gaps_view_kit.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/costs_words/costs_words.h"

enum {
    BOOK_SEEDS = 2000,
    BOOK_JAN = 20819,
    BOOK_FEB = 20850,
    BOOK_DEC = 20788,
    BOOK_EVENING_S = 36000,
    BOOK_LENGTH_S = 21600,
    BOOK_CANCELLED = 3
};

static costs_book book_state;
static money_venue_venue book_venue;
static money_sales_shared_sales book_sales;
static costs_month_scratch book_scratch;
static costs_gaps book_gaps;
static costs_month book_month;
static costs_ask_plan book_plan;
static money_venue_shifts_shift book_shifts[MONEY_VENUE_PER_EVENT];
static _Alignas(16) unsigned char book_arena[ASK_MONEY_ARENA_BYTES];
static char book_text[ASK_MONEY_TEXT_BYTES + 1];

static uint64_t rng_next(uint64_t *state) {
    *state += UINT64_C(0x9E3779B97F4A7C15);
    return core_mix64(*state);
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
    book_state.n_lines++;
    line->fact = ++book_state.last_fact;
    line->how = how;
    line->result = MONEY_COSTS_IS_COST;
    line->added_day = BOOK_DEC;
    line->name_bytes = (uint16_t)snprintf(line->name, sizeof line->name, "Line%u", index + 1u);
    return book_state.n_lines;
}

static void draw_rate_days(money_costs_rate_set *rate, uint64_t draw) {
    uint8_t days = (uint8_t)((draw & 127u) | ((draw & 256u) != 0u ? 127u : 0u));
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
    rate->fact = ++book_state.last_fact;
    rate->line = line;
    rate->since_day = BOOK_DEC + (int32_t)((draw >> 9) % 62u);
    rate->vat = vats[(draw >> 32) & 3u];
    rate->paid = (uint8_t)((draw >> 34) % 3u);
    draw_rate_days(rate, draw);
    if ((draw >> 44) % 3u != 0u) put_id(rate->series, (uint8_t)(((draw >> 46) % 2u) + 1u));
}

static void add_usual(uint64_t *rng, uint32_t line) {
    money_costs_usual_set *usual = &book_state.usual[book_state.n_usual];
    uint64_t draw = rng_next(rng);
    book_state.n_usual++;
    usual->fact = ++book_state.last_fact;
    usual->line = line;
    usual->since_day = BOOK_DEC + (int32_t)(draw % 62u);
    usual->days = (uint8_t)(((draw >> 8) & 127u) | (((draw >> 15) & 1u) != 0u ? 127u : 0u));
    usual->number = ((draw >> 16) % 6u == 0u) ? 0u : (uint32_t)(((draw >> 20) % 20u) + 1u);
    usual->state = MONEY_COSTS_USUAL_IS_SET;
    if ((draw >> 28) % 3u != 0u) put_id(usual->series, (uint8_t)(((draw >> 30) % 2u) + 1u));
}

static void add_event(uint64_t *rng, uint8_t tag) {
    money_venue_event *event = &book_venue.calendar.events[book_venue.calendar.n_events];
    uint64_t draw = rng_next(rng);
    int32_t day = BOOK_JAN + (int32_t)(draw % 31u);
    book_venue.calendar.n_events++;
    event->used = 1;
    event->core.brand = 1;
    event->core.status = ((draw >> 16) % 5u == 0u) ? BOOK_CANCELLED : 0;
    put_id(event->core.event_id, tag);
    put_id(event->series, (uint8_t)(((draw >> 8) % 2u) + 1u));
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + BOOK_EVENING_S;
    event->core.end_utc = event->core.start_utc + BOOK_LENGTH_S;
}

__attribute__((noinline)) static void build_book(uint64_t seed) {
    static const uint8_t hows[4] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT,
                                    MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_PER_PERSON_EVENT};
    uint64_t rng = seed;
    uint32_t n_lines = (uint32_t)(rng_next(&rng) % 3u) + 1u;
    uint32_t n_events = (uint32_t)(rng_next(&rng) % 5u) + 1u;
    reset_book();
    for (uint32_t idx = 0; idx < n_lines; idx++) {
        uint32_t line = add_line(hows[rng_next(&rng) % 4u], idx);
        uint32_t n_rates = (uint32_t)(rng_next(&rng) % 6u);
        uint32_t n_usual = (uint32_t)(rng_next(&rng) % 6u);
        for (uint32_t step = 0; step < n_rates; step++) add_rate(&rng, line);
        for (uint32_t step = 0; step < n_usual; step++) add_usual(&rng, line);
    }
    for (uint32_t idx = 0; idx < n_events; idx++) add_event(&rng, (uint8_t)(idx + 1u));
}

static bool call_fill(uint16_t tool, const char *json) {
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

static void reckon_month(void) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_month_reckon(&input, &book_scratch, &book_month);
}

static void find_gaps(void) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_gaps_find(&input, &book_scratch, &book_gaps);
}

typedef struct line_total {
    int64_t gross;
    uint64_t number;
} line_total;

static void add_night_to_total(ctest_t *test, uint32_t line, uint32_t off, line_total *total) {
    costs_night_input one = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                             .picked = &book_scratch.picked, .day = BOOK_JAN + (int32_t)off};
    costs_night_reckon(&one, &book_scratch.gathered, &book_scratch.reckoned);
    for (uint32_t idx = 0; idx < book_scratch.reckoned.n_rows; idx++) {
        const costs_night_row *row = &book_scratch.reckoned.row[idx];
        if (row->line != line) continue;
        CHECK(test, row->known);
        total->gross += row->cents + row->vat_cents;
        total->number += row->number;
    }
}

static void check_month_costs(ctest_t *test, const costs_gap *gap) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .goods = {.known = true}, .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_month_reckon(&input, &book_scratch, &book_month);
    for (uint32_t off = 0; off < book_month.n_nights; off++) {
        if ((gap->nights & (1u << off)) != 0u) CHECK(test, book_month.night[off].cost_cents >= 0);
    }
}

static bool check_month_total(ctest_t *test, const costs_gap *gap, uint32_t count) {
    line_total want = {.gross = gap->each_cents * (int64_t)count, .number = gap->each_number * (uint64_t)count};
    line_total total = {0};
    costs_pick(&book_state, BOOK_JAN, BOOK_FEB - 1, &book_scratch.picked);
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) != 0u) add_night_to_total(test, gap->line[0], off, &total);
    }
    check_month_costs(test, gap);
    CHECK_EQ_I64(test, total.gross, want.gross);
    CHECK_EQ_U64(test, total.number, want.number);
    return total.gross == want.gross && total.number == want.number;
}

__attribute__((noinline)) static bool says_each(const char *amount) {
    char several[48];
    char single[48];
    (void)snprintf(several, sizeof several, " %s EUR each, ", amount);
    (void)snprintf(single, sizeof single, " %s EUR, VAT ", amount);
    return strstr(book_text, several) != NULL || strstr(book_text, single) != NULL;
}

static bool read_gap_look(const costs_gap *gap, const char *each_words, char req[256], int64_t *seen_out) {
    (void)snprintf(req, 256u, "{\"month\":\"2027-01\",\"gap\":\"%s\",\"usual\":true}", gap->key);
    if (!call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_READ) return false;
    if (!says_each(each_words) || !book_plan.look.stands) return false;
    *seen_out = book_plan.look.seen;
    return true;
}

__attribute__((noinline)) static bool check_look_and_store(ctest_t *test, const costs_gap *gap, char *each_words) {
    char req[256];
    int64_t look_seen = 0;
    uint32_t before = book_state.n_entries;
    if (!read_gap_look(gap, each_words, req, &look_seen)) return false;
    (void)snprintf(req, sizeof req, "{\"month\":\"2027-01\",\"gap\":\"%s\",\"usual\":true,\"confirm\":true,\"seen\":%lld}",
                   gap->key, (long long)look_seen);
    if (!call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_CHANGED) return false;
    if (book_plan.count == 0u || before + book_plan.count > COSTS_ENTRIES_CAP) return false;
    for (uint32_t idx = 0; idx < book_plan.count; idx++) {
        const money_costs_entry_set *entry = &book_plan.entries[idx];
        CHECK_EQ_I64(test, entry->amount_cents, gap->each_cents);
        CHECK_EQ_U64(test, entry->number, gap->each_number);
        book_state.entry[book_state.n_entries++].said = *entry;
    }
    if (!check_month_total(test, gap, book_plan.count)) return false;
    find_gaps();
    return costs_gaps_named(&book_gaps, core_str_from_cstr(gap->key)) == NULL;
}

__attribute__((noinline)) static void check_fill_matches_gap(ctest_t *test, const costs_gap *gap, const char *each_words) {
    char date[16];
    char req[256];
    char number_words[32];
    core_buf_t date_buf;
    core_buf_t num_buf;
    int32_t first_day = BOOK_JAN;
    if (book_state.line[gap->line[0] - 1u].how == MONEY_COSTS_PER_PERSON_EVENT) return;
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) != 0u) { first_day = BOOK_JAN + (int32_t)off; break; }
    }
    CORE_BUF_START(&date_buf, date);
    CORE_BUF_START(&num_buf, number_words);
    costs_words_day(&date_buf, first_day);
    costs_words_quarters(&num_buf, (uint32_t)gap->each_number);
    date[core_buf_len(&date_buf)] = '\0';
    number_words[core_buf_len(&num_buf)] = '\0';
    (void)snprintf(req, sizeof req,
                   "{\"month\":\"2027-01\",\"rows\":[{\"line\":\"Line%u\",\"date\":\"%s\",\"number\":%s}]}",
                   gap->line[0], date, number_words);
    CHECK(test, call_fill(MONEY_TOOL_FILL_COSTS, req));
    CHECK_EQ_U64(test, book_plan.outcome, MONEY_OUTCOME_READ);
    CHECK(test, says_each(each_words));
}

static costs_gap book_picked_gap;

static void add_fixed_rate(uint32_t line, int32_t since, uint16_t vat, uint8_t estimated) {
    money_costs_rate_set *rate = &book_state.rate[book_state.n_rates].said;
    book_state.n_rates++;
    rate->fact = ++book_state.last_fact;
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
    usual->fact = ++book_state.last_fact;
    usual->line = line;
    usual->since_day = since;
    usual->days = MONEY_COSTS_WEEKDAYS_ALL;
    usual->number = number;
    usual->state = MONEY_COSTS_USUAL_IS_SET;
}

static void add_position(uint32_t line, uint8_t position) {
    costs_position *pos = &book_state.position[book_state.n_positions];
    book_state.n_positions++;
    pos->fact = ++book_state.last_fact;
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
    uint32_t count = heavy_crew ? 8u : ((uint32_t)(rng_next(rng) % 4u) + 1u);
    for (uint32_t idx = 0; idx < count; idx++) {
        uint64_t draw = rng_next(rng);
        uint32_t line = add_line(hows[draw % 4u], idx);
        int32_t since = (heavy_crew || (draw & 16u) != 0u || (draw & 4u) != 0u) ? BOOK_DEC : BOOK_JAN + (int32_t)((draw >> 3) % 28u);
        add_fixed_rate(line, since, vats[(draw >> 8) & 3u], 0u);
        if (heavy_crew || (draw & 16u) != 0u) add_position(line, (uint8_t)((idx % 8u) + 1u));
        else if ((draw & 32u) != 0u) add_fixed_usual(line, BOOK_JAN + (int32_t)((draw >> 10) % 28u), 4u);
    }
    if ((rng_next(rng) & 1u) != 0u) {
        uint32_t bill = add_line(MONEY_COSTS_PER_MONTH, count);
        add_fixed_rate(bill, BOOK_DEC, 1900u, 1u);
    }
}

__attribute__((noinline)) static void build_answerable_book(uint64_t seed) {
    uint64_t rng = seed + UINT64_C(0x55555555);
    bool heavy_crew = (seed % 20u) == 0u;
    uint32_t nights = heavy_crew ? 12u : ((uint32_t)(rng_next(&rng) % 27u) + 5u);
    uint8_t tag = 1u;
    reset_book();
    add_answerable_lines(&rng, heavy_crew);
    for (uint32_t off = 0; off < nights; off++) {
        uint32_t per_night = (uint32_t)(rng_next(&rng) % 2u) + 1u;
        for (uint32_t event = 0; event < per_night; event++) add_day_event(BOOK_JAN + (int32_t)off, tag++);
    }
}

static bool try_gap_answer(const char *key, const char *body) {
    static char req[1024];
    (void)snprintf(req, sizeof req, "{\"month\":\"2027-01\",\"gap\":\"%s\",%s}", key, body);
    if (!call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_READ) return false;
    if (!book_plan.look.stands) return false;
    (void)snprintf(req, sizeof req,
                   "{\"month\":\"2027-01\",\"gap\":\"%s\",%s,\"confirm\":true,\"seen\":%lld}",
                   key, body, (long long)book_plan.look.seen);
    if (!call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_CHANGED) return false;
    if (book_plan.count == 0u || book_plan.count > COSTS_ASK_FILL_MAX) return false;
    if (book_state.n_entries + book_plan.count > COSTS_ENTRIES_CAP) return false;
    for (uint32_t idx = 0; idx < book_plan.count; idx++) {
        book_state.entry[book_state.n_entries++].said = book_plan.entries[idx];
    }
    return true;
}

static bool answer_via_view(bool use_usual, char key_out[COSTS_GAP_KEY_BYTES]) {
    static gaps_view_answer ans;
    gaps_view_scene scene = {.book = &book_state, .venue = &book_venue, .month = &book_month,
                             .gaps = &book_gaps, .first = BOOK_JAN};
    if (!gaps_view_build_answer(&scene, use_usual, &ans) || !ans.has_question) return false;
    memcpy(key_out, ans.key, COSTS_GAP_KEY_BYTES);
    return try_gap_answer(ans.key, ans.body);
}

static void note_gap_kind(const costs_gap *gap, uint32_t seen[4]) {
    if (gap->kind == COSTS_GAP_CREW) seen[0]++;
    else if (gap->kind == COSTS_GAP_LINE) seen[1]++;
    else seen[2]++;
    if (gap->kind == COSTS_GAP_LINE && strchr(gap->key + 5, '-') != NULL) seen[3]++;
}

static void answer_first_question(ctest_t *test, bool use_usual, uint32_t seen[4]) {
    char key[COSTS_GAP_KEY_BYTES] = {0};
    book_picked_gap = book_gaps.gap[0];
    note_gap_kind(&book_picked_gap, seen);
    CHECK(test, answer_via_view(use_usual, key));
    CHECK_EQ_STR(test, key, book_picked_gap.key);
    find_gaps();
    CHECK(test, costs_gaps_named(&book_gaps, core_str_from_cstr(key)) == NULL);
}

static void check_answerable_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t seen[4] = {0};
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        build_answerable_book(seed);
        reckon_month();
        find_gaps();
        for (uint32_t step = 0u; book_gaps.count > 0u && step < 64u; step++) {
            answer_first_question(test, (step & 1u) == 0u, seen);
        }
        CHECK_EQ_U64(test, book_gaps.count, 0u);
        CHECK_EQ_U64(test, book_gaps.left_out, 0u);
    }
    CHECK(test, seen[0] > 0u && seen[1] > 0u && seen[2] > 0u && seen[3] > 0u);
}

static void t_answerable_1_to_125(ctest_t *test) { check_answerable_range(test, 1u, 125u); }
static void t_answerable_126_to_250(ctest_t *test) { check_answerable_range(test, 126u, 250u); }
static void t_answerable_251_to_375(ctest_t *test) { check_answerable_range(test, 251u, 375u); }
static void t_answerable_376_to_500(ctest_t *test) { check_answerable_range(test, 376u, 500u); }
static void t_answerable_501_to_625(ctest_t *test) { check_answerable_range(test, 501u, 625u); }
static void t_answerable_626_to_750(ctest_t *test) { check_answerable_range(test, 626u, 750u); }
static void t_answerable_751_to_875(ctest_t *test) { check_answerable_range(test, 751u, 875u); }
static void t_answerable_876_to_1000(ctest_t *test) { check_answerable_range(test, 876u, 1000u); }
static void t_answerable_1001_to_1125(ctest_t *test) { check_answerable_range(test, 1001u, 1125u); }
static void t_answerable_1126_to_1250(ctest_t *test) { check_answerable_range(test, 1126u, 1250u); }
static void t_answerable_1251_to_1375(ctest_t *test) { check_answerable_range(test, 1251u, 1375u); }
static void t_answerable_1376_to_1500(ctest_t *test) { check_answerable_range(test, 1376u, 1500u); }
static void t_answerable_1501_to_1625(ctest_t *test) { check_answerable_range(test, 1501u, 1625u); }
static void t_answerable_1626_to_1750(ctest_t *test) { check_answerable_range(test, 1626u, 1750u); }
static void t_answerable_1751_to_1875(ctest_t *test) { check_answerable_range(test, 1751u, 1875u); }
static void t_answerable_1876_to_2000(ctest_t *test) { check_answerable_range(test, 1876u, 2000u); }

static bool pick_suggested_gap(void) {
    for (uint32_t pick = 0u; pick < book_gaps.count; pick++) {
        if (book_gaps.gap[pick].kind != COSTS_GAP_LINE || !book_gaps.gap[pick].suggested) continue;
        book_picked_gap = book_gaps.gap[pick];
        return true;
    }
    return false;
}

static void check_agree_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t answered = 0u;
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        char each_words[48];
        core_buf_t each_buf;
        build_book(seed);
        reckon_month();
        find_gaps();
        if (!pick_suggested_gap()) continue;
        CORE_BUF_START(&each_buf, each_words);
        costs_words_cents(&each_buf, book_picked_gap.each_cents);
        each_words[core_buf_len(&each_buf)] = '\0';
        check_fill_matches_gap(test, &book_picked_gap, each_words);
        CHECK(test, check_look_and_store(test, &book_picked_gap, each_words));
        answered++;
    }
    CHECK(test, answered > 25u);
}

static void t_agree_1_to_500(ctest_t *test) { check_agree_range(test, 1u, 500u); }
static void t_agree_501_to_1000(ctest_t *test) { check_agree_range(test, 501u, 1000u); }
static void t_agree_1001_to_1500(ctest_t *test) { check_agree_range(test, 1001u, 1500u); }
static void t_agree_1501_to_2000(ctest_t *test) { check_agree_range(test, 1501u, 2000u); }

static void check_original_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t answered = 0u;
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        uint32_t steps = 0u;
        build_book(seed);
        reckon_month();
        find_gaps();
        while (book_gaps.count > 0u && steps < 64u) {
            char key[COSTS_GAP_KEY_BYTES] = {0};
            CHECK(test, answer_via_view((steps & 1u) == 0u, key));
            find_gaps();
            CHECK(test, costs_gaps_named(&book_gaps, core_str_from_cstr(key)) == NULL);
            answered++;
            steps++;
        }
        CHECK_EQ_U64(test, book_gaps.count, 0u);
        CHECK_EQ_U64(test, book_gaps.left_out, 0u);
    }
    CHECK(test, answered > 0u);
}

static void t_original_1_to_250(ctest_t *test) { check_original_range(test, 1u, 250u); }
static void t_original_251_to_500(ctest_t *test) { check_original_range(test, 251u, 500u); }
static void t_original_501_to_750(ctest_t *test) { check_original_range(test, 501u, 750u); }
static void t_original_751_to_1000(ctest_t *test) { check_original_range(test, 751u, 1000u); }
static void t_original_1001_to_1250(ctest_t *test) { check_original_range(test, 1001u, 1250u); }
static void t_original_1251_to_1500(ctest_t *test) { check_original_range(test, 1251u, 1500u); }
static void t_original_1501_to_1750(ctest_t *test) { check_original_range(test, 1501u, 1750u); }
static void t_original_1751_to_2000(ctest_t *test) { check_original_range(test, 1751u, 2000u); }

CTEST_SUITE("ask_money_gaps_books",
            {"agree_1_to_500", t_agree_1_to_500}, {"agree_501_to_1000", t_agree_501_to_1000},
            {"agree_1001_to_1500", t_agree_1001_to_1500}, {"agree_1501_to_2000", t_agree_1501_to_2000},
            {"original_1_to_250", t_original_1_to_250}, {"original_251_to_500", t_original_251_to_500},
            {"original_501_to_750", t_original_501_to_750}, {"original_751_to_1000", t_original_751_to_1000},
            {"original_1001_to_1250", t_original_1001_to_1250}, {"original_1251_to_1500", t_original_1251_to_1500},
            {"original_1501_to_1750", t_original_1501_to_1750}, {"original_1751_to_2000", t_original_1751_to_2000},
            {"answerable_1_to_125", t_answerable_1_to_125}, {"answerable_126_to_250", t_answerable_126_to_250},
            {"answerable_251_to_375", t_answerable_251_to_375}, {"answerable_376_to_500", t_answerable_376_to_500},
            {"answerable_501_to_625", t_answerable_501_to_625}, {"answerable_626_to_750", t_answerable_626_to_750},
            {"answerable_751_to_875", t_answerable_751_to_875}, {"answerable_876_to_1000", t_answerable_876_to_1000},
            {"answerable_1001_to_1125", t_answerable_1001_to_1125}, {"answerable_1126_to_1250", t_answerable_1126_to_1250},
            {"answerable_1251_to_1375", t_answerable_1251_to_1375}, {"answerable_1376_to_1500", t_answerable_1376_to_1500},
            {"answerable_1501_to_1625", t_answerable_1501_to_1625}, {"answerable_1626_to_1750", t_answerable_1626_to_1750},
            {"answerable_1751_to_1875", t_answerable_1751_to_1875}, {"answerable_1876_to_2000", t_answerable_1876_to_2000})
