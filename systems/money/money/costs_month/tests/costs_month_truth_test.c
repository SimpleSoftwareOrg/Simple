#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_month/tests/costs_month_kit.h"

enum { STORIES = 400, DAYS = 31, EVENTS = 8, SAIDS = 20, PARTS = 3, MONTH_LINES = 2, LINES = 4, PLACES = 16 };

enum {
    NIGHT_GAPS = COSTS_MONTH_GAP_NO_SALES | COSTS_MONTH_GAP_NO_VAT | COSTS_MONTH_GAP_NIGHT_COST | COSTS_MONTH_GAP_LIMIT |
                 COSTS_MONTH_GAP_OVERFLOW
};

typedef struct truth_month {
    int64_t nights;
    int64_t below;
    int64_t gross;
    int64_t net;
    int64_t month;
    int64_t ahead;
    int64_t ahead_below;
    uint32_t n_nights;
    uint32_t n_to_come;
    uint32_t n_rows;
    uint32_t n_unknown;
} truth_month;

typedef struct truth_line {
    int64_t entry[PARTS];
    int64_t share[PARTS];
    bool has_entry[PARTS];
    bool has_share[PARTS];
    int64_t rate;
} truth_line;

static truth_line monthly[MONTH_LINES];
static bool live[DAYS];
static bool any_event[DAYS];
static bool sold_on[DAYS];
static uint64_t seed;

static uint32_t draw(uint32_t below) {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return ((seed >> 11) % below) & UINT32_MAX;
}

static int32_t draw_day(void) {
    uint32_t offset = draw(DAYS);
    return offset & INT32_MAX;
}

static int64_t draw_cents(void) {
    int64_t cents = draw(9000);
    return cents + 1;
}

static void story_nights(void) {
    for (uint32_t day = 0; day < DAYS; day++) live[day] = any_event[day] = sold_on[day] = false;
    for (uint8_t number = 1; number <= EVENTS; number++) {
        int32_t day = draw_day();
        kit_event(number, KIT_JANUARY + day, 1);
        any_event[day] = true;
        if (draw(4) == 0) kit_cancel(number);
        else live[day] = true;
    }
    for (uint32_t index = 0; index < EVENTS; index++) sold_on[draw_day()] = true;
    for (uint32_t day = 0; day < DAYS; day++) {
        int64_t bar = draw_cents();
        int32_t night = day & INT32_MAX;
        if (sold_on[day]) kit_sales(KIT_JANUARY + night, bar, draw_cents(), 0);
    }
}

static bool told_before(uint32_t line, int32_t day, uint8_t part) {
    for (uint32_t index = 0; index < kit_book.n_entries; index++) {
        const money_costs_entry_set *said = &kit_book.entry[index].said;
        if (said->line == line && said->day == day && said->part == part) return true;
    }
    for (uint32_t index = 0; index < kit_book.n_bills; index++) {
        const costs_bill *bill = &kit_book.bill[index];
        if (bill->said.line == line && bill->rows[0].day == day && bill->rows[0].part == part) return true;
    }
    return false;
}

static void story_night_costs(void) {
    for (uint32_t index = 0; index < SAIDS; index++) {
        kit_said said = {.line = 1 + draw(2), .part = draw(PARTS) & UINT8_MAX, .state = MONEY_COSTS_ENTRY_REAL};
        said.day = KIT_JANUARY + draw_day();
        said.cents = draw_cents();
        if (draw(3) == 0) said.state = MONEY_COSTS_ENTRY_ESTIMATED;
        if (told_before(said.line, said.day, said.part)) continue;
        if (draw(4) == 0) (void)kit_bill(said);
        else (void)kit_entry(said);
    }
}

static void story_month_line(uint32_t number) {
    truth_line *truth = &monthly[number];
    *truth = (truth_line){.rate = draw(2) == 0 ? draw_cents() : 0};
    (void)kit_month_line(MONEY_COSTS_IS_COST, truth->rate);
    for (uint8_t part = 0; part < PARTS; part++) {
        kit_said said = {.line = kit_book.n_lines, .day = KIT_JANUARY, .part = part, .state = MONEY_COSTS_ENTRY_REAL};
        said.cents = draw_cents();
        if (draw(3) == 0) {
            (void)kit_entry(said);
            truth->has_entry[part] = true;
            truth->entry[part] = said.cents;
        }
        if (draw(4) == 0) {
            said.cents = draw_cents();
            (void)kit_bill(said);
            truth->has_share[part] = true;
            truth->share[part] = said.cents;
        }
    }
}

static bool naive_parts(const truth_line *truth, int64_t *sum) {
    bool other = false;
    for (uint32_t part = 0; part < PARTS; part++) {
        if (!truth->has_entry[part] && !truth->has_share[part]) continue;
        *sum += truth->has_share[part] ? truth->share[part] : truth->entry[part];
        if (part != 0) other = true;
    }
    return other;
}

static void naive_month_line(const truth_line *truth, truth_month *all) {
    int64_t sum = 0;
    bool first_said = truth->has_entry[0] || truth->has_share[0];
    bool other = naive_parts(truth, &sum);
    if (!first_said && truth->rate == 0 && !other) {
        all->n_unknown++;
        all->n_rows++;
        return;
    }
    if (!first_said && truth->rate != 0) {
        if (other) all->n_unknown++;
        else sum += truth->rate;
    }
    all->n_rows++;
    all->month += sum;
}

static bool real_on(int32_t day) {
    static costs_night_place places[PLACES];
    for (uint32_t line = 1; line <= kit_book.n_lines; line++) {
        if (kit_book.line[line - 1].result == MONEY_COSTS_IS_INVESTMENT) continue;
        size_t count = kit_places(day, line, places, PLACES);
        for (size_t index = 0; index < count && index < PLACES; index++)
            if (places[index].source.counted) return true;
    }
    return false;
}

static void naive_night(truth_month *all, int32_t day) {
    const costs_night *night = kit_reckon(KIT_JANUARY + day);
    all->n_nights++;
    all->nights += night->cost_cents;
    all->below += night->below_cents;
    all->gross += night->income.gross_cents;
    all->net += night->income.net_cents;
}

static void naive_ahead(truth_month *all, int32_t day) {
    static costs_night_place places[PLACES];
    for (uint32_t line = 1; line <= kit_book.n_lines; line++) {
        bool below = kit_book.line[line - 1].result == MONEY_COSTS_IS_INVESTMENT;
        size_t count = kit_places(day, line, places, PLACES);
        for (size_t index = 0; index < count && index < PLACES; index++) {
            const costs_source *source = &places[index].source;
            bool told = source->from == COSTS_FROM_ENTRY || source->from == COSTS_FROM_BILL;
            if (told && source->counted) *(below ? &all->ahead_below : &all->ahead) += source->cents;
        }
    }
}

static bool to_come(int32_t day, int32_t tonight) {
    return day > tonight || (day == tonight && !sold_on[day] && live[day]);
}

static void naive_day(truth_month *all, int32_t day, int32_t tonight) {
    bool took = live[day] || (!any_event[day] && sold_on[day]);
    if (to_come(day, tonight)) {
        if (live[day]) all->n_to_come++;
        naive_ahead(all, KIT_JANUARY + day);
        return;
    }
    if (took || sold_on[day] || real_on(KIT_JANUARY + day)) naive_night(all, day);
    else all->below += kit_reckon(KIT_JANUARY + day)->below_cents;
}

static truth_month naive(int32_t tonight) {
    truth_month all = {.nights = 0};
    for (int32_t day = 0; day < DAYS; day++) naive_day(&all, day, tonight);
    if (tonight < 0) return all;
    for (uint32_t number = 0; number < MONTH_LINES; number++) naive_month_line(&monthly[number], &all);
    return all;
}

static bool same_nights(const truth_month *all, const costs_month *month) {
    return month->n_nights == all->n_nights && month->n_to_come == all->n_to_come && month->night_cents == all->nights &&
           month->gross_cents == all->gross && month->net_cents == all->net;
}

static bool same_rows(const truth_month *all, const costs_month *month) {
    int64_t below = 0;
    for (uint32_t index = 0; index < month->n_below; index++) below += month->below[index].cents;
    if (month->ahead_cents != all->ahead || month->ahead_below_cents != all->ahead_below) return false;
    return below == all->below && month->month_cents == all->month && month->n_rows == all->n_rows;
}

static bool one_story(uint32_t story) {
    int32_t tonight;
    truth_month all;
    const costs_month *month;
    kit_month_reset();
    seed = 0x9E3779B97F4A7C15u * (story + 1);
    (void)costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    (void)kit_rate(1, draw_cents(), 0);
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    story_nights();
    story_night_costs();
    for (uint32_t number = 0; number < MONTH_LINES; number++) story_month_line(number);
    tonight = draw_day() + 1;
    if (draw(8) == 0) tonight = -1;
    all = naive(tonight);
    month = kit_month(KIT_JANUARY, KIT_JANUARY + tonight);
    if (month->n_incomplete != 0 && (month->gaps & NIGHT_GAPS) == 0) return false;
    return same_nights(&all, month) && same_rows(&all, month);
}

static void t_the_month_is_the_sum_of_its_nights_and_rows(ctest_t *test) {
    uint32_t wrong = 0;
    for (uint32_t story = 0; story < STORIES; story++)
        if (!one_story(story)) wrong++;
    CHECK_EQ_U64(test, wrong, 0);
}

CTEST_SUITE("costs_month_truth",
            {"the_month_is_the_sum_of_its_nights_and_rows", t_the_month_is_the_sum_of_its_nights_and_rows})
