#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { DAY_TEXT_BYTES = 16 };

static const args_field date_field = {.name = "date", .wrong = "date must be a day such as 2026-12-05"};
static const args_field from_field = {.name = "from_date", .missing = "from_date is required with to_date",
                                      .wrong = "from_date must be a day such as 2026-12-01"};
static const args_field to_field = {.name = "to_date", .missing = "to_date is required with from_date",
                                    .wrong = "to_date must be a day such as 2026-12-07"};

static void read_range(const recipes_ask_run *run, recipes_ask_nights *nights) {
    args_field first = args_old_spelling(run->reader, &from_field, "from");
    args_field last = args_old_spelling(run->reader, &to_field, "to");
    if (argday_day_2000(run->reader, &first, &nights->from) == ARGS_FAILED) return;
    if (argday_day_2000(run->reader, &last, &nights->until) == ARGS_FAILED) return;
    if (nights->until < nights->from) {
        args_fail(run->reader, "to_date must not be before from_date");
    } else if (nights->until - nights->from >= RECIPES_ASK_NIGHTS_MAX) {
        args_fail(run->reader, "from_date to to_date spans at most 400 nights");
    }
}

static void read_date(const recipes_ask_run *run, recipes_ask_nights *nights) {
    if (argday_day_2000(run->reader, &date_field, &nights->from) == ARGS_FAILED) return;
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

static bool is_ranged(const args_reader *reader) {
    return args_value(reader, "from_date") != NULL || args_value(reader, "to_date") != NULL || args_value(reader, "from") != NULL ||
           args_value(reader, "to") != NULL;
}

bool recipes_ask_read_nights(const recipes_ask_run *run, recipes_ask_nights *nights) {
    static const char *const keys[] = {"date", "from_date", "to_date", "from", "to"};
    bool dated = args_value(run->reader, "date") != NULL;
    bool ranged = is_ranged(run->reader);
    memset(nights, 0, sizeof *nights);
    recipes_ask_known(run, keys, sizeof keys / sizeof keys[0]);
    if (args_failing(run->reader)) return false;
    if (dated && ranged) {
        args_fail(run->reader, "give date, or from_date and to_date, not both");
    } else if (!dated && !ranged) {
        args_fail(run->reader, "date, or from_date and to_date, is required");
    } else if (dated) {
        read_date(run, nights);
    } else {
        read_range(run, nights);
    }
    check_kept(run, nights, dated ? "date" : "from_date");
    return !args_failing(run->reader);
}

static trade_drain_rc drain_night(const recipes_ask_run *run, const recipes_sold_night *night) {
    trade_drain_input input = recipes_book_tables(run->book, night->lines, night->count, &run->scratch->tables);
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
        nights->full += recipes_sold_full(sold) ? 1u : 0u;
        nights->own = nights->own || run->scratch->tables.own_count > 0u;
    }
    return true;
}

static void put_day(rows *builder, int32_t day) {
    char text[DAY_TEXT_BYTES];
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, RECIPES_ASK_KEY_TEXT, (core_str_t){text, bytes});
}

void recipes_ask_nights_full(rows *builder, const recipes_ask_nights *nights) {
    if (nights->full == 0u) return;
    recipes_ask_line(builder, "");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, nights->full);
    rows_literal(builder, nights->full == 1u ? " night" : " nights");
    rows_literal(builder, " sold 256 products or more; products past the 256th, if any, are missing here.\n");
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
