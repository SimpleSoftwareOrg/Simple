#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static costs_month_scratch nights_scratch;
static costs_gaps nights_out;
static costs_gaps normal_out;

static const costs_gaps *run_nights(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                               .first = first, .tonight = tonight};
    costs_gaps_find_nights(&input, &nights_scratch, &nights_out);
    return &nights_out;
}

static const costs_gaps *run_normal(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                               .first = first, .tonight = tonight};
    costs_gaps_find(&input, &nights_scratch, &normal_out);
    return &normal_out;
}

static uint64_t next_rand(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static void record_pairs(const costs_gaps *gaps, uint64_t pairs[COSTS_MONTH_NIGHTS_CAP]) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0u; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind == COSTS_GAP_BILL) continue;
        for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
            if ((gap->nights & (1u << off)) == 0u) continue;
            for (uint32_t slot = 0u; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
                pairs[off] |= 1ULL << (gap->line[slot] - 1u);
            }
        }
    }
}

static bool night_hits_cap(const costs_gaps *nights, uint32_t off) {
    for (uint32_t index = 0u; index < nights->count && index < COSTS_GAPS_MAX; index++) {
        const costs_gap *gap = &nights->gap[index];
        if (gap->kind != COSTS_GAP_NIGHT || (gap->nights & (1u << off)) == 0u) continue;
        if (gap->n_lines >= COSTS_GAP_LINES_MAX || gap->entries >= COSTS_GAPS_SAVE_MAX) return true;
    }
    return false;
}

static void seed_random_rules(uint64_t *rng) {
    uint32_t n_lines = (uint32_t)(next_rand(rng) % 10u) + 1u;
    for (uint32_t index = 0u; index < n_lines; index++) {
        uint8_t how = (uint8_t)(next_rand(rng) % 6u + 1u);
        uint32_t line = gaps_line(how, MONEY_COSTS_IS_COST, GAPS_SINCE);
        if (next_rand(rng) % 2u == 0u) (void)gaps_position(line, (uint8_t)(index % 4u + 1u), GAPS_SINCE);
        if (next_rand(rng) % 3u != 0u) {
            uint32_t fact = gaps_rate_from(line, GAPS_DEC + (int32_t)(next_rand(rng) % 50u),
                                           (int64_t)(next_rand(rng) % 50u + 1u) * 100, MONEY_COSTS_WEEKDAYS_ALL);
            gaps_rate_series(fact, (uint8_t)(next_rand(rng) % 3u));
        }
        if (next_rand(rng) % 2u == 0u) {
            uint32_t fact = gaps_usual_from(line, GAPS_DEC + (int32_t)(next_rand(rng) % 50u),
                                            (uint32_t)(next_rand(rng) % 12u), MONEY_COSTS_WEEKDAYS_ALL);
            gaps_usual_series(fact, (uint8_t)(next_rand(rng) % 3u));
        }
    }
}

static void seed_random_month(uint64_t *rng) {
    uint32_t events = (uint32_t)(next_rand(rng) % 10u);
    gaps_kit_reset();
    seed_random_rules(rng);
    for (uint8_t event = 1u; event <= events; event++) {
        gaps_event(event, GAPS_JAN + (int32_t)(next_rand(rng) % 28u), (uint8_t)(next_rand(rng) % 3u));
        if (next_rand(rng) % 5u == 0u) gaps_cancel(event);
    }
    for (uint32_t index = 0u; index < 8u && gaps_book.n_lines > 0u; index++) {
        uint32_t line = (uint32_t)(next_rand(rng) % gaps_book.n_lines) + 1u;
        int32_t day = GAPS_JAN + (int32_t)(next_rand(rng) % 28u);
        (void)gaps_entry((gaps_said){.line = line, .day = day, .cents = 1000});
    }
    if (next_rand(rng) % 2u == 0u) gaps_sale(GAPS_JAN + (int32_t)(next_rand(rng) % 28u), 50000);
}

static void t_nights_order_and_keys(ctest_t *test) {
    uint32_t crew;
    uint32_t other;
    uint32_t bill;
    const costs_gaps *gaps;
    gaps_kit_reset();
    other = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    crew = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    bill = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(crew, 1u, GAPS_SINCE);
    (void)gaps_rate_from(crew, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(other, GAPS_SINCE, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1u, GAPS_JAN + 4, 1u);
    gaps_event(2u, GAPS_JAN + 1, 1u);
    gaps = run_nights(GAPS_JAN, GAPS_JAN + 10);
    CHECK_EQ_U64(test, gaps->count, 3u);
    CHECK_EQ_STR(test, gaps->gap[0].key, "night-02");
    CHECK_EQ_U64(test, gaps->gap[0].kind, COSTS_GAP_NIGHT);
    CHECK_EQ_U64(test, gaps->gap[0].nights, 1u << 1);
    CHECK(test, gaps->gap[0].line[0] == crew && gaps->gap[0].line[1] == other);
    CHECK_EQ_STR(test, gaps->gap[1].key, "night-05");
    CHECK(test, gaps->gap[2].kind == COSTS_GAP_BILL && gaps->gap[2].line[0] == bill);
}

static void t_nights_limit_eight_lines_then_remainder(ctest_t *test) {
    const costs_gaps *gaps;
    gaps_kit_reset();
    for (uint32_t index = 0u; index < 10u; index++) {
        uint32_t line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
        if (index >= 5u) (void)gaps_position(line, (uint8_t)(index - 4u), GAPS_SINCE);
        (void)gaps_rate_from(line, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    }
    gaps_event(1u, GAPS_JAN + 1, 1u);
    gaps = run_nights(GAPS_JAN, GAPS_JAN + 5);
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK_EQ_U64(test, gaps->gap[0].n_lines, COSTS_GAP_LINES_MAX);
    CHECK(test, gaps->gap[0].line[0] == 6u && gaps->gap[0].line[4] == 10u && gaps->gap[0].line[5] == 1u);
    for (uint32_t slot = 0u; slot < gaps->gap[0].n_lines; slot++) {
        (void)gaps_entry((gaps_said){.line = gaps->gap[0].line[slot], .day = GAPS_JAN + 1, .cents = 100});
    }
    gaps = run_nights(GAPS_JAN, GAPS_JAN + 5);
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK_EQ_STR(test, gaps->gap[0].key, "night-02");
    CHECK_EQ_U64(test, gaps->gap[0].n_lines, 2u);
    CHECK(test, gaps->gap[0].line[0] == 4u && gaps->gap[0].line[1] == 5u);
}

static void t_nights_limit_twenty_four_entries_per_event(ctest_t *test) {
    const costs_gaps *gaps;
    gaps_kit_reset();
    for (uint32_t index = 0u; index < 3u; index++) {
        uint32_t line = gaps_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST, GAPS_SINCE);
        (void)gaps_rate_from(line, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    }
    for (uint8_t event = 1u; event <= 12u; event++) gaps_event(event, GAPS_JAN + 1, 1u);
    gaps = run_nights(GAPS_JAN, GAPS_JAN + 5);
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK_EQ_U64(test, gaps->gap[0].n_lines, 2u);
    CHECK_EQ_U64(test, gaps->gap[0].entries, COSTS_GAPS_SAVE_MAX);
    for (uint8_t event = 1u; event <= 12u; event++) {
        (void)gaps_entry((gaps_said){.line = 1u, .day = GAPS_JAN + 1, .event = event, .cents = 100});
        (void)gaps_entry((gaps_said){.line = 2u, .day = GAPS_JAN + 1, .event = event, .cents = 100});
    }
    gaps = run_nights(GAPS_JAN, GAPS_JAN + 5);
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK_EQ_STR(test, gaps->gap[0].key, "night-02");
    CHECK(test, gaps->gap[0].n_lines == 1u && gaps->gap[0].line[0] == 3u);
}

static void t_suggest_matches_line_gap(ctest_t *test) {
    uint32_t cleaning;
    uint32_t door;
    costs_fit_ask ask;
    costs_fit_suggestion sug;
    const costs_gap *line_gap;
    gaps_kit_reset();
    cleaning = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    door = gaps_line(MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(cleaning, GAPS_JAN + 10, 1200, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(cleaning, GAPS_JAN + 5, 10u, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(door, GAPS_SINCE, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(door, GAPS_SINCE, 4u, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1u, GAPS_JAN + 1, 1u);
    line_gap = gaps_get(run_normal(GAPS_JAN, GAPS_JAN + 5), "line-1");
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = cleaning,
                          .day = GAPS_JAN + 1, .month_last = GAPS_LAST_JAN};
    sug = costs_gaps_suggest(&ask);
    CHECK(test, line_gap != NULL && sug.known);
    CHECK(test, sug.number == line_gap->each_number && sug.cents == line_gap->each_cents);
    CHECK_EQ_I64(test, sug.since_day, line_gap->since_day);
    ask.line = door;
    CHECK(test, !costs_gaps_suggest(&ask).known);
}

static uint64_t random_normal_pairs[COSTS_MONTH_NIGHTS_CAP];
static uint64_t random_night_pairs[COSTS_MONTH_NIGHTS_CAP];

static void t_random_months_same_pairs(ctest_t *test) {
    uint64_t rng = UINT64_C(0x9e3779b97f4a7c15);
    uint32_t checked = 0u;
    for (uint32_t trial = 0u; trial < 100u; trial++) {
        const costs_gaps *normal;
        const costs_gaps *nights;
        memset(random_normal_pairs, 0, sizeof random_normal_pairs);
        memset(random_night_pairs, 0, sizeof random_night_pairs);
        seed_random_month(&rng);
        normal = run_normal(GAPS_JAN, GAPS_LAST_JAN + 1);
        nights = run_nights(GAPS_JAN, GAPS_LAST_JAN + 1);
        if (normal->left_out != 0u || nights->left_out != 0u) continue;
        record_pairs(normal, random_normal_pairs);
        record_pairs(nights, random_night_pairs);
        for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
            CHECK(test, (random_night_pairs[off] & ~random_normal_pairs[off]) == 0u);
            if (!night_hits_cap(nights, off)) CHECK_EQ_U64(test, random_normal_pairs[off], random_night_pairs[off]);
        }
        checked++;
    }
    CHECK(test, checked > 50u);
}

CTEST_SUITE("costs_gaps_nights",
            {"nights_order_and_keys", t_nights_order_and_keys},
            {"nights_limit_eight_lines_then_remainder", t_nights_limit_eight_lines_then_remainder},
            {"nights_limit_twenty_four_entries_per_event", t_nights_limit_twenty_four_entries_per_event},
            {"suggest_matches_line_gap", t_suggest_matches_line_gap},
            {"random_months_same_pairs", t_random_months_same_pairs})
