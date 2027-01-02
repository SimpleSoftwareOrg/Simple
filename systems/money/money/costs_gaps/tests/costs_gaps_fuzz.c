#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_split.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

enum { FUZZ_LINES = 8, FUZZ_EVENTS = 12 };

typedef struct feed {
    const uint8_t *bytes;
    size_t left;
} feed;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool condition) {
    if (!condition) abort();
}

static uint8_t take(feed *from) {
    if (from->left == 0) return 0;
    from->left--;
    return *from->bytes++;
}

static int32_t take_day(feed *from) {
    return GAPS_DEC + (int32_t)(take(from) % 65);
}

static void fuzz_add_line(feed *from) {
    if (gaps_book.n_lines >= FUZZ_LINES) return;
    (void)gaps_line((uint8_t)(take(from) % 6 + 1), (uint8_t)(take(from) % 4 + 1), take_day(from));
}

static void fuzz_add_rate(feed *from, uint32_t line) {
    uint8_t flags;
    uint8_t days;
    uint32_t fact;
    money_costs_rate_set *said;
    if (gaps_book.n_lines == 0 || gaps_book.n_rates >= 16) return;
    flags = take(from);
    days = take(from) & 127u;
    fact = gaps_rate_from(line, take_day(from), (int64_t)take(from) * 100, (flags & 1u) != 0u ? 0u : days);
    said = &gaps_book.rate[gaps_book.n_rates - 1u].said;
    if ((flags & 1u) != 0u) said->none_days = days;
    said->paid = flags % 3u;
    said->vat = (uint16_t)((flags % 4u) * 500u);
    gaps_rate_series(fact, take(from) % 4);
    if (take(from) % 3 == 0) gaps_rate_est(fact, (uint16_t)(take(from) * 10u));
    if (take(from) % 7 == 0) gaps_rate_state(fact, MONEY_COSTS_RATE_IS_ENDED);
}

static void fuzz_add_usual(feed *from, uint32_t line) {
    uint8_t num;
    if (gaps_book.n_lines == 0 || gaps_book.n_usual >= 16) return;
    num = take(from) % 6u == 0u ? 0u : take(from) % 40u;
    gaps_usual_series(gaps_usual_from(line, take_day(from), num, take(from) & 127u), take(from) % 4);
}

static void fuzz_add_position(feed *from, uint32_t line) {
    if (gaps_book.n_lines == 0 || gaps_book.n_positions >= 12) return;
    (void)gaps_position(line, (uint8_t)(take(from) % 4 + 1), take_day(from));
}

static void fuzz_add_entry(feed *from, uint32_t line) {
    if (gaps_book.n_lines == 0 || gaps_book.n_entries >= 20) return;
    (void)gaps_entry((gaps_said){.line = line, .day = take_day(from), .part = take(from) % 2,
                                 .state = (uint8_t)(take(from) % 2 + 1), .cents = (int64_t)take(from) * 10});
}

static void fuzz_add_bill(feed *from, uint32_t line) {
    if (gaps_book.n_lines == 0 || gaps_book.n_bills >= 8) return;
    (void)gaps_bill((gaps_said){.line = line, .day = take_day(from), .cents = (int64_t)take(from) * 10});
}

static void fuzz_add_sale(feed *from) {
    if (gaps_sales.n_nights >= 8) return;
    gaps_sale(GAPS_JAN + (int32_t)(take(from) % 31), (int64_t)take(from) * 100);
}

static void fuzz_op_rule(feed *from, uint8_t action, uint32_t line) {
    if (action == 0) fuzz_add_line(from);
    else if (action == 1) fuzz_add_rate(from, line);
    else if (action == 2) fuzz_add_usual(from, line);
}

static void fuzz_op(feed *from, uint8_t action, uint32_t line) {
    if (action < 3) fuzz_op_rule(from, action, line);
    else if (action == 3) fuzz_add_position(from, line);
    else if (action == 4) fuzz_add_entry(from, line);
    else if (action == 5) fuzz_add_bill(from, line);
    else if (action == 6) fuzz_add_sale(from);
}

static int32_t seed_fuzz(feed *from) {
    int32_t tonight = take_day(from);
    uint8_t events = take(from) % FUZZ_EVENTS;
    for (uint8_t event = 1; event <= events; event++) {
        gaps_event(event, GAPS_JAN + (int32_t)(take(from) % 31), take(from) % 4);
        if (take(from) % 5 == 0) gaps_cancel(event);
    }
    return tonight;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static costs_gaps want;
    feed from = {.bytes = data, .left = size};
    int32_t tonight;
    gaps_kit_reset();
    tonight = seed_fuzz(&from);
    while (from.left != 0) {
        uint8_t action = take(&from) % 7;
        uint32_t line = gaps_book.n_lines != 0 ? (uint32_t)(take(&from) % gaps_book.n_lines) + 1u : 1u;
        fuzz_op(&from, action, line);
    }
    gaps_model_run(tonight, &want);
    require(memcmp(gaps_run(GAPS_JAN, tonight), &want, sizeof want) == 0);
    return 0;
}
