#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static const char stock_prefix[] = "Stock: ";

typedef struct recipes_ask_sums {
    int64_t millilitres;
    int64_t pieces;
    int64_t unsized;
    bool over;
    uint8_t reserved[7];
} recipes_ask_sums;

enum { GROUP_EMPTY = 0, GROUP_SHOWN = 1, GROUP_CUT = 2 };

typedef struct recipes_ask_drained_view {
    const recipes_ask_run *run;
    const recipes_ask_nights *nights;
} recipes_ask_drained_view;

static bool stock_named(const recipes_category *category) {
    return category != NULL && core_str_starts_with(core_str_from_bounded(category->name, sizeof category->name), core_str_from_cstr(stock_prefix));
}

static uint32_t home_of(const recipes_book *book, uint32_t stock) {
    const recipes_item *item = recipes_book_item(book, stock);
    uint32_t count = item == NULL ? 0u : item->group_count;
    for (uint32_t index = 0; index < count && index < RECIPES_KEEP_GROUPS; index++) {
        if (stock_named(recipes_book_category(book, item->groups[index]))) return item->groups[index];
    }
    return 0;
}

static void add_to(int64_t *sum, int64_t amount, bool *over) {
    if ((amount > 0 && *sum > INT64_MAX - amount) || (amount < 0 && *sum < INT64_MIN - amount)) {
        *over = true;
        return;
    }
    *sum += amount;
}

static void sum_line(recipes_ask_sums *sums, const trade_drain_line *line) {
    if (!line->sized) {
        add_to(&sums->unsized, line->amount_milli, &sums->over);
    } else if (line->unit == RECIPES_UNIT_ML) {
        add_to(&sums->millilitres, line->amount_milli, &sums->over);
    } else {
        add_to(&sums->pieces, line->amount_milli, &sums->over);
    }
}

static void put_whole(rows *builder, const trade_drain_line *line) {
    bool millilitres = line->unit == RECIPES_UNIT_ML;
    bool one = line->whole == 1 || line->whole == -1;
    rows_literal(builder, ", ");
    rows_signed(builder, RECIPES_ASK_KEY_NUMBER, line->whole);
    if (millilitres) {
        rows_literal(builder, one ? " bottle of " : " bottles of ");
    } else {
        rows_literal(builder, one ? " pack of " : " packs of ");
    }
    recipes_ask_amount(builder, line->size_milli);
    rows_literal(builder, recipes_ask_unit_word(line->unit, line->size_milli));
    if (line->rest_milli == 0) return;
    rows_literal(builder, " and ");
    recipes_ask_amount(builder, line->rest_milli);
    rows_literal(builder, recipes_ask_unit_word(line->unit, line->rest_milli));
}

static void fill_line(rows *builder, const recipes_book *book, const trade_drain_line *line) {
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    rows_literal(builder, "- ");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, line->stock);
    rows_literal(builder, " | ");
    recipes_ask_stock_name(builder, book, line->stock);
    rows_literal(builder, ": ");
    recipes_ask_amount(builder, line->amount_milli);
    if (!line->sized) {
        rows_literal(builder, ", no size yet\n");
        return;
    }
    rows_literal(builder, recipes_ask_unit_word(line->unit, line->amount_milli));
    put_whole(builder, line);
    rows_literal(builder, "\n");
}

static void put_sum(rows *builder, int64_t amount, const char *unit, bool *first) {
    if (amount == 0) return;
    rows_literal(builder, *first ? " " : " and ");
    recipes_ask_amount(builder, amount);
    rows_literal(builder, unit);
    *first = false;
}

static void fill_sums(rows *builder, const recipes_ask_sums *sums, const char *name) {
    bool first = true;
    recipes_ask_line(builder, "Total ");
    recipes_ask_name(builder, name);
    rows_literal(builder, ":");
    if (sums->over) {
        rows_literal(builder, " too large to add up\n");
        return;
    }
    put_sum(builder, sums->millilitres, " ml", &first);
    put_sum(builder, sums->pieces, " pieces", &first);
    put_sum(builder, sums->unsized, " without a size", &first);
    rows_literal(builder, first ? " nothing\n" : "\n");
}

static bool cut_here(rows *builder) {
    if (rows_shown(builder) <= RECIPES_ASK_PAGE_BYTES) return false;
    recipes_ask_line(builder, "More stock items not shown; ask for fewer nights.\n");
    return true;
}

static void group_head(rows *builder, const char *name) {
    recipes_ask_line(builder, "");
    recipes_ask_name(builder, name);
    rows_literal(builder, "\n");
}

static int fill_group(rows *builder, const recipes_ask_run *run, uint32_t group, const char *name) {
    const trade_drain_output *total = &run->scratch->total;
    recipes_ask_sums sums;
    bool shown = false;
    memset(&sums, 0, sizeof sums);
    for (uint32_t index = 0; index < total->line_count && index < TRADE_DRAIN_LINES_MAX; index++) {
        if (home_of(run->book, total->lines[index].stock) != group) continue;
        if (cut_here(builder)) return GROUP_CUT;
        if (!shown) group_head(builder, name);
        shown = true;
        fill_line(builder, run->book, &total->lines[index]);
        sum_line(&sums, &total->lines[index]);
    }
    if (shown) fill_sums(builder, &sums, name);
    return shown ? GROUP_SHOWN : GROUP_EMPTY;
}

static void fill_unrecipied(rows *builder, const trade_drain_output *total) {
    if (total->unrecipied_count == 0u) return;
    recipes_ask_line(builder, "");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, total->unrecipied_count);
    rows_literal(builder, total->unrecipied_count == 1u ? " product was" : " products were");
    rows_literal(builder, " sold without a recipe and drained nothing here; see list_missing_recipes.\n");
}

static void fill_left_out(rows *builder, const recipes_ask_drained_view *asked) {
    fill_unrecipied(builder, &asked->run->scratch->total);
    recipes_ask_nights_full(builder, asked->nights);
}

static void fill_drain(rows *builder, const void *subject) {
    const recipes_ask_drained_view *asked = subject;
    const recipes_book *book = asked->run->book;
    uint32_t categories = book->category_count < RECIPES_KEEP_CATEGORIES ? book->category_count : RECIPES_KEEP_CATEGORIES;
    int drained = GROUP_EMPTY;
    recipes_ask_nights_head(builder, asked->nights, "Stock drained");
    if (asked->nights->found == 0u) return;
    for (uint32_t index = 0; index <= categories && drained != GROUP_CUT; index++) {
        const recipes_category *category = index < categories ? &book->categories[index] : NULL;
        int result = GROUP_EMPTY;
        if (category == NULL) {
            result = fill_group(builder, asked->run, 0, "Not in a Stock: category");
        } else if (stock_named(category)) {
            result = fill_group(builder, asked->run, category->group, category->name);
        }
        if (result != GROUP_EMPTY) drained = result;
    }
    if (drained == GROUP_EMPTY) recipes_ask_line(builder, "Nothing sold drains stock by today's recipes.\n");
    fill_left_out(builder, asked);
}

void recipes_ask_drain(const recipes_ask_run *run) {
    recipes_ask_nights nights;
    recipes_ask_drained_view drained = {.run = run, .nights = &nights};
    if (!recipes_ask_read_nights(run, &nights)) {
        recipes_ask_say_failure(run);
        return;
    }
    if (!recipes_ask_drained(run, &nights)) return;
    recipes_ask_reply(run, fill_drain, &drained, 0);
}
