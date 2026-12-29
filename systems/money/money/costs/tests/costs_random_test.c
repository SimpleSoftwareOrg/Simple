#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

enum { ROUNDS = 60, FACTS_PER_ROUND = 160, LINES = 6, DAYS = 24, PICKED_DAYS = 6, FIRST_DAY = KIT_NOVEMBER_THURSDAY };

static costs_book book;
static costs_picked picked;
static kit_night night;
static uint64_t seed;

static uint32_t draw(uint32_t below) {
    seed = seed * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    return (uint32_t)(seed >> 33) % below;
}

static uint8_t drawn_series(void) {
    return (uint8_t)(draw(3) * 5u % 7u);
}

static uint32_t drawn_earlier(uint32_t one_in) {
    return draw(one_in) == 0 && book.last_fact > 0 ? 1 + draw(book.last_fact) : 0;
}

static void random_rate(uint32_t line) {
    kit_rate said = {.line = line, .since = FIRST_DAY + (int32_t)draw(DAYS), .series = drawn_series(),
                     .cents = draw(5) * 1000, .days = (uint8_t)draw(128), .replaces = drawn_earlier(6)};
    uint32_t kind = draw(10);
    said.none_days = (uint8_t)(draw(3) == 0 ? ~said.days & (uint8_t)draw(128) & 127 : 0);
    if (kind == 0) said = (kit_rate){.line = line, .since = said.since, .state = MONEY_COSTS_RATE_IS_WITHDRAWN,
                                     .replaces = said.replaces};
    if (kind == 1 || kind == 2) said = (kit_rate){.line = line, .since = said.since,
                                                  .series = draw(3) == 0 ? said.series : 0,
                                                  .state = MONEY_COSTS_RATE_IS_ENDED};
    (void)kit_rate_said(&book, said);
}

static void random_bill(uint32_t line) {
    money_costs_bill_row rows[3];
    int32_t day = FIRST_DAY + (int32_t)draw(DAYS - 3);
    uint16_t count = (uint16_t)(1 + draw(3));
    for (uint16_t index = 0; index < count; index++) {
        rows[index] = kit_book_row(day + index, (uint8_t)draw(3), (uint8_t)(draw(4) == 0), 100 + draw(900));
    }
    (void)kit_book_bill(&book, line, rows, count);
}

static void random_entry(uint32_t line) {
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = FIRST_DAY + (int32_t)draw(DAYS), .event = (uint8_t)draw(3),
                                      .part = (uint8_t)(draw(5) == 0), .state = (uint8_t)(1 + draw(3)),
                                      .cents = draw(900), .replaces = drawn_earlier(2)});
}

static void random_crew(uint32_t line) {
    uint8_t series = drawn_series();
    uint8_t weekdays = (uint8_t)(1 + draw(127));
    (void)kit_usual_on(&book, line, &(kit_crew){series, weekdays, draw(4)});
}

static void random_fact(void) {
    uint32_t line = 1 + draw(LINES);
    switch (draw(8)) {
    case 0:
    case 1: random_rate(line); break;
    case 2: random_bill(line); break;
    case 3: if (book.last_fact > 0) kit_withdraw(&book, line, 1 + draw(book.last_fact)); break;
    case 4: (void)kit_book_position(&book, line, FIRST_DAY + (int32_t)draw(DAYS), (uint8_t)(1 + draw(2))); break;
    case 5: random_crew(line); break;
    default: random_entry(line);
    }
}

static void random_night(void) {
    kit_night_clear(&night);
    kit_night_event(&night, 1, drawn_series());
    if (draw(2) == 0) kit_night_event(&night, 2, drawn_series());
    for (uint32_t index = draw(4); index > 0; index--) {
        uint8_t position = (uint8_t)(1 + draw(2));
        uint32_t quarters = draw(4);
        kit_night_shift(&night, position, quarters, (int64_t)draw(3) * 1000 - 1000);
    }
    night.around.gone = draw(12) == 0;
}

static bool dead(uint32_t slot) {
    const money_costs_rate_set *mine = &book.rate[slot].said;
    bool gone = mine->state == MONEY_COSTS_RATE_IS_WITHDRAWN;
    for (uint32_t index = slot + 1; index < book.n_rates; index++) {
        gone = gone || (book.rate[index].said.line == mine->line && book.rate[index].said.replaces == mine->fact);
    }
    return gone;
}

static uint64_t rank_of(const money_costs_rate_set *mine) {
    return (uint64_t)(uint32_t)mine->since_day << 32 | mine->fact;
}

static bool ends_every_kind(uint32_t slot, uint32_t line, int32_t day) {
    const money_costs_rate_set *mine = &book.rate[slot].said;
    if (mine->line != line || mine->since_day > day || mine->state != MONEY_COSTS_RATE_IS_ENDED) return false;
    return costs_no_id(mine->series) && !dead(slot);
}

static uint64_t cut_of(uint32_t line, int32_t day) {
    uint64_t cut = 0;
    for (uint32_t index = 0; index < book.n_rates; index++) {
        uint64_t rank = rank_of(&book.rate[index].said);
        if (ends_every_kind(index, line, day) && rank > cut) cut = rank;
    }
    return cut;
}

typedef struct asked {
    uint32_t line;
    const costs_when *when;
    uint64_t cut;
    bool own;
} asked;

static bool speaks_to(uint32_t slot, const asked *what) {
    const money_costs_rate_set *mine = &book.rate[slot].said;
    uint8_t bit = (uint8_t)(1u << what->when->weekday);
    bool meant = what->own ? costs_same_id(mine->series, what->when->series) : costs_no_id(mine->series);
    bool speaks = mine->state == MONEY_COSTS_RATE_IS_ENDED || ((mine->amount_days | mine->none_days) & bit) != 0;
    if (mine->line != what->line || mine->since_day > what->when->day || rank_of(mine) < what->cut) return false;
    return meant && speaks && !dead(slot);
}

static const money_costs_rate_set *last_word(uint32_t line, const costs_when *when, bool own) {
    asked what = {line, when, cut_of(line, when->day), own};
    const money_costs_rate_set *best = NULL;
    for (uint32_t index = 0; index < book.n_rates; index++) {
        const money_costs_rate_set *mine = &book.rate[index].said;
        if (speaks_to(index, &what) && (best == NULL || rank_of(mine) > rank_of(best))) best = mine;
    }
    return best;
}

static uint8_t kind_of(const money_costs_rate_set *mine, uint8_t weekday) {
    if (mine == NULL) return COSTS_RATE_SILENT;
    if (mine->state == MONEY_COSTS_RATE_IS_ENDED) return COSTS_RATE_END;
    return (mine->amount_days >> weekday & 1) != 0 ? COSTS_RATE_AMOUNT : COSTS_RATE_NONE;
}

static uint32_t rate_faults(uint32_t line, int32_t day, uint8_t series) {
    costs_when when = {.day = day, .weekday = costs_weekday(day)};
    if (series != 0) kit_book_id(when.series, series);
    const money_costs_rate_set *all = last_word(line, &when, false);
    const money_costs_rate_set *own = series == 0 ? NULL : last_word(line, &when, true);
    const money_costs_rate_set *right = own == NULL ? all : own;
    if (own != NULL && kind_of(all, when.weekday) == COSTS_RATE_END && rank_of(all) > rank_of(own)) right = all;
    costs_rate_answer got = costs_rate_for(&book, line, &when);
    uint8_t kind = kind_of(right, when.weekday);
    if (got.kind != kind) return 1;
    return kind != COSTS_RATE_SILENT && got.fact != right->fact ? 1 : 0;
}

static bool same_source(const costs_source *left, const costs_source *right) {
    bool money = left->cents == right->cents && left->vat_cents == right->vat_cents;
    bool origin = left->from == right->from && left->why == right->why && left->fact == right->fact;
    bool marks = left->counted == right->counted && left->estimated == right->estimated;
    return money && origin && marks && left->flags == right->flags && left->number == right->number;
}

static uint32_t place_faults(const kit_spot *spot) {
    night.around.picked = NULL;
    costs_source whole = kit_source(&book, &night, spot);
    night.around.picked = &picked;
    costs_source some = kit_source(&book, &night, spot);
    return same_source(&whole, &some) ? 0 : 1;
}

static uint32_t pick_faults(uint32_t line, int32_t day) {
    uint32_t faults = 0;
    for (uint8_t place = 0; place < 6; place++) {
        faults += place_faults(&(kit_spot){line, day, (uint8_t)(place / 2), (uint8_t)(place % 2)});
    }
    return faults;
}

static uint32_t day_faults(int32_t day) {
    uint32_t faults = 0;
    random_night();
    for (uint32_t line = 1; line <= LINES; line++) {
        faults += rate_faults(line, day, 0) + rate_faults(line, day, 5) + rate_faults(line, day, 3);
        faults += pick_faults(line, day);
    }
    return faults;
}

static uint32_t round_faults(uint32_t round) {
    seed = round * UINT64_C(7919) + 11;
    kit_fresh(&book);
    for (uint32_t line = 0; line < LINES; line++) (void)kit_book_line(&book, (uint8_t)(1 + (line + round) % 6));
    for (uint32_t fact = 0; fact < FACTS_PER_ROUND; fact++) random_fact();
    int32_t first = FIRST_DAY + (int32_t)draw(DAYS - PICKED_DAYS);
    costs_pick(&book, first, first + PICKED_DAYS - 1, &picked);
    uint32_t faults = 0;
    for (int32_t day = first; day < first + PICKED_DAYS; day++) faults += day_faults(day);
    return faults;
}

static void t_facts_drawn_at_random_answer_as_a_plain_search(ctest_t *test) {
    for (uint32_t round = 0; round < ROUNDS; round++) CHECK_EQ_U64(test, round_faults(round), 0);
}

CTEST_SUITE("costs_random", {"a_plain_search_agrees", t_facts_drawn_at_random_answer_as_a_plain_search})
