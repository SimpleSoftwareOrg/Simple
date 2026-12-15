#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { DAY_TEXT_BYTES = 16 };

static const args_field date_field = {.name = "date", .wrong = "date must be a day such as 2026-12-05"};
static const args_field from_field = {.name = "from", .missing = "from is required with to",
                                      .wrong = "from must be a day such as 2026-12-01"};
static const args_field to_field = {.name = "to", .missing = "to is required with from", .wrong = "to must be a day such as 2026-12-07"};

static void read_range(const recipes_ask_run *run, recipes_ask_nights *nights) {
    (void)argday_day_2000(run->reader, &from_field, &nights->from);
    (void)argday_day_2000(run->reader, &to_field, &nights->until);
    if (args_failing(run->reader)) return;
    if (nights->until < nights->from) {
        args_fail(run->reader, "to must not be before from");
    } else if (nights->until - nights->from >= RECIPES_ASK_NIGHTS_MAX) {
        args_fail(run->reader, "from to to spans at most 400 nights");
    }
}

static void read_date(const recipes_ask_run *run, recipes_ask_nights *nights) {
    (void)argday_day_2000(run->reader, &date_field, &nights->from);
    nights->until = nights->from;
    nights->one = true;
}

static void check_kept(const recipes_ask_run *run, const recipes_ask_nights *nights, const char *name) {
    static const char lead[] = " must be on or after ";
    static const char tail[] = ": only the last 400 nights of sales are kept";
    char rest[sizeof lead + DAY_TEXT_BYTES + sizeof tail];
    int32_t oldest = recipes_sold_oldest(run->sold);
    size_t used = sizeof lead - 1u;
    if (args_failing(run->reader) || oldest == 0 || nights->from >= oldest) return;
    memcpy(rest, lead, used);
    used += eutime_day_to_text(oldest, rest + used, DAY_TEXT_BYTES);
    memcpy(rest + used, tail, sizeof tail);
    args_fail_named(run->reader, name, rest);
}

bool recipes_ask_read_nights(const recipes_ask_run *run, recipes_ask_nights *nights) {
    static const char *const keys[] = {"date", "from", "to"};
    bool dated = args_value(run->reader, "date") != NULL;
    bool ranged = args_value(run->reader, "from") != NULL || args_value(run->reader, "to") != NULL;
    memset(nights, 0, sizeof *nights);
    recipes_ask_known(run, keys, 3);
    if (args_failing(run->reader)) return false;
    if (dated && ranged) {
        args_fail(run->reader, "give date, or from and to, not both");
    } else if (!dated && !ranged) {
        args_fail(run->reader, "date, or from and to, is required");
    } else if (dated) {
        read_date(run, nights);
    } else {
        read_range(run, nights);
    }
    check_kept(run, nights, dated ? "date" : "from");
    return !args_failing(run->reader);
}

static uint32_t bounded(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static trade_drain_rc drain_night(const recipes_ask_run *run, const recipes_sold_night *night) {
    trade_drain_input input = {.recipes = run->book->recipes,
                               .recipe_count = bounded(run->book->recipe_count, RECIPES_KEEP_RECIPES),
                               .sizes = run->book->sizes,
                               .size_count = bounded(run->book->size_count, RECIPES_KEEP_SIZES),
                               .sold = night->lines,
                               .sold_count = bounded(night->count, RECIPES_SOLD_PRODUCTS)};
    trade_drain_rc result = trade_drain_run(&input, &run->scratch->night);
    if (result != TRADE_DRAIN_OK) return result;
    return trade_drain_add(&run->scratch->total, &run->scratch->night);
}

static void fail_drain(const recipes_ask_run *run, trade_drain_rc result) {
    if (result == TRADE_DRAIN_FULL) {
        recipes_ask_fail_text(run, "Failed: these nights name more than 256 stock items or products; ask for fewer nights.");
    } else if (result == TRADE_DRAIN_OVERFLOW) {
        recipes_ask_fail_text(run, "Failed: the drained amounts are too large to add up; ask for fewer nights.");
    } else {
        recipes_ask_fail_text(run, "Failed: the recipes are not available.");
    }
}

bool recipes_ask_drained(const recipes_ask_run *run, recipes_ask_nights *nights) {
    trade_drain_clear(&run->scratch->total);
    for (int32_t night = nights->from; night <= nights->until; night++) {
        const recipes_sold_night *sold = recipes_sold_night_of(run->sold, night);
        trade_drain_rc result;
        if (sold == NULL) continue;
        result = drain_night(run, sold);
        if (result != TRADE_DRAIN_OK) {
            fail_drain(run, result);
            return false;
        }
        nights->found++;
    }
    return true;
}

static void put_day(rows *builder, int32_t day) {
    char text[DAY_TEXT_BYTES];
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, RECIPES_ASK_KEY_TEXT, (core_str_t){text, bytes});
}

void recipes_ask_nights_head(rows *builder, const recipes_ask_nights *nights, const char *head) {
    recipes_ask_line(builder, head);
    if (nights->one) {
        rows_literal(builder, " on the night of ");
        put_day(builder, nights->from);
        rows_literal(builder, nights->found == 0u ? ": no sales are kept for it.\n" : ":\n");
        return;
    }
    rows_literal(builder, " on the nights ");
    put_day(builder, nights->from);
    rows_literal(builder, " to ");
    put_day(builder, nights->until);
    rows_literal(builder, ", ");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, nights->found);
    rows_literal(builder, nights->found == 1u ? " night with sales" : " nights with sales");
    rows_literal(builder, nights->found == 0u ? ".\n" : ":\n");
}
