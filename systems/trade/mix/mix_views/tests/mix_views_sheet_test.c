#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

enum { PLACE_BYTES = ROWS_TAIL_MAX, JSON_BYTES = 32768, WORD_BYTES = 256, MANY = 41, FIRST_GROUP = 100, FIRST_POS = 900, SAME_NIGHTS = 40, SAME_RECEIPTS = 6 };

static unsigned char place[PLACE_BYTES];
static char json[JSON_BYTES];
static char word[WORD_BYTES];
static mix_views_bar_scratch sheet_scratch;

static core_str_t plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static mix_views_bar_read asking(const mix_sales_book *book, int32_t night, uint32_t most) {
    return (mix_views_bar_read){.book = book, .scratch = &sheet_scratch, .night = night, .groups_most = most,
                                .products_most = most};
}

static bool collect(const mix_views_bar_read *read, uint32_t *bytes) {
    return mix_views_bar_collect(read, place, sizeof place, bytes);
}

static const char *written(uint32_t bytes) {
    rows_words words = {.place = word, .capacity = sizeof word, .shown = plain, .broken = core_str_from_cstr("(broken)")};
    json_writer_t writer;
    core_buf_t buffer;
    rows_place row = {0};
    rows_data data;
    if (!rows_data_open(&data, place, bytes, &mix_views_bar_table)) return "not opened";
    if (!core_buf_init(&buffer, json, sizeof json) || !json_w_init(&writer, &buffer)) return "no writer";
    while (rows_data_next(&data, &row)) {
        if (!rows_data_write(&data, row, &words, &writer)) return "not written";
    }
    return json_w_done(&writer) ? core_buf_cstr(&buffer) : "not done";
}

static const char *bar(const mix_sales_book *book, int64_t bar_cents, uint32_t most) {
    uint32_t bytes = 0;
    mix_views_bar_read read = asking(book, NIGHT, most);
    read.bar_cents = bar_cents;
    return collect(&read, &bytes) ? written(bytes) : "refused";
}

static mix_sales_row *row_of(mix_sales_book *book, uint32_t receipt) {
    for (uint32_t index = 0; index < MIX_SALES_ROWS; index++) {
        if (book->rows[index].receipt == receipt) return &book->rows[index];
    }
    return NULL;
}

static void t_the_table_holds_facts_and_all_but_the_night_is_money(ctest_t *test) {
    CHECK(test, rows_table_sound(&mix_views_bar_table) && rows_table_facts(&mix_views_bar_table));
    for (uint32_t index = 0; index < mix_views_bar_table.column_count; index++) {
        const rows_field *column = &mix_views_bar_table.columns[index];
        CHECK(test, column->class == (strcmp(column->name, "id") == 0 ? ROWS_CLASS_OPEN : ROWS_CLASS_MONEY));
    }
}

static void t_the_bar_of_a_night_counts_only_normal_bar_receipts(ctest_t *test) {
    CHECK_EQ_STR(test, bar(stock_night(), 1750, 40),
                 "{\"id\":\"2026-01-09\",\"night_day\":20462,\"final\":true,\"sold\":\"known\",\"bar_cents\":1750,\"receipts_cents\":1750,"
                 "\"discount_cents\":0,\"above_cents\":0,\"other_groups_cents\":null,\"other_products_cents\":null,\"other_products_milli\":null,"
                 "\"groups\":[{\"name\":\"Beer\",\"cents\":900},{\"name\":\"Spirits\",\"cents\":600},{\"cents\":250,\"name\":null}],"
                 "\"products\":[{\"name\":\"Lager\",\"sold_milli\":2000,\"cents\":900,\"inventory\":null},"
                 "{\"name\":\"Rum\",\"sold_milli\":1000,\"cents\":600,\"inventory\":null},"
                 "{\"inventory\":\"7777\",\"sold_milli\":1000,\"cents\":250,\"name\":null}]}");
}

static void t_what_money_has_and_what_the_receipts_have_stand_apart(ctest_t *test) {
    CHECK(test, strstr(bar(stock_night(), 2000, 40), "\"bar_cents\":2000,\"receipts_cents\":1750,") != NULL);
    CHECK(test, strstr(bar(stock_night(), 1700, 40), "\"bar_cents\":1700,\"receipts_cents\":1750,") != NULL);
}

static void t_discounts_surcharges_refunds_and_lost_lines_are_gaps(ctest_t *test) {
    mix_sales_book *book = stock_night();
    row_of(book, 41)->total_cents = 850;
    row_of(book, 46)->total_cents = 300;
    CHECK(test, strstr(bar(book, 1050, 40), "\"receipts_cents\":1050,\"discount_cents\":750,\"above_cents\":50,") != NULL);
    row_of(book, 46)->kind = MIX_KIND_REFUND;
    row_of(book, 46)->total_cents = 200;
    CHECK(test, strstr(bar(book, 950, 40), "\"receipts_cents\":950,\"discount_cents\":750,\"above_cents\":-50,") != NULL);
    row_of(book, 41)->line_first = book->lines_written;
    CHECK(test, strstr(bar(book, 950, 40), "\"receipts_cents\":200,\"discount_cents\":0,\"above_cents\":-50,") != NULL);
}

static void t_a_void_receipt_and_a_void_line_count_nowhere(ctest_t *test) {
    static const mix_kit_line with_void[] = {{"1001", 1000, 450, 0}, {"1002", 1000, 600, MIX_KEPT_VOID}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 7, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL,
                                .count = 2, .lines = with_void});
    views_sell(&(views_receipt){.receipt = 8, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_DELETED,
                                .count = 1, .lines = three_lagers});
    row_of(book, 7)->total_cents = 450;
    CHECK(test, strstr(bar(book, 450, 40), "\"sold\":\"known\",\"bar_cents\":450,\"receipts_cents\":450,") != NULL);
    CHECK(test, strstr(bar(book, 450, 40), "\"groups\":[{\"name\":\"Beer\",\"cents\":450}],") != NULL &&
                strstr(bar(book, 450, 40), "\"products\":[{\"name\":\"Lager\",\"sold_milli\":1000,\"cents\":450,\"inventory\":null}]}") != NULL);
}

static const char night_of_nothing[] =
    "{\"id\":\"2026-01-09\",\"night_day\":20462,\"final\":true,\"sold\":\"unknown\",\"bar_cents\":0,\"receipts_cents\":null,"
    "\"discount_cents\":null,\"above_cents\":null,\"other_groups_cents\":null,\"other_products_cents\":null,"
    "\"other_products_milli\":null,\"groups\":[],\"products\":[]}";

static void t_a_night_with_no_lines_says_that_and_nothing_else(ctest_t *test) {
    mix_sales_book *book = stock_menu();
    CHECK_EQ_STR(test, bar(book, 0, 40), night_of_nothing);
    kit_money(5, NIGHT, 1200, 0);
    CHECK(test, strstr(bar(book, 1200, 40), "\"sold\":\"unknown\",\"bar_cents\":1200,\"receipts_cents\":null,") != NULL &&
                strstr(bar(book, 1200, 40), "\"groups\":[],\"products\":[]}") != NULL);
}

static void t_door_receipts_alone_say_the_bar_sold_nothing(ctest_t *test) {
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 9, .night = NIGHT, .reg = MIX_REG_DOOR, .status = MIX_STATUS_NORMAL,
                                .count = 1, .lines = three_lagers});
    CHECK(test, strstr(bar(book, 0, 40), "\"sold\":\"none\",\"bar_cents\":0,") != NULL && strstr(bar(book, 0, 40), "\"groups\":[],\"products\":[]}") != NULL);
    CHECK(test, strstr(bar(book, 500, 40), "\"sold\":\"unknown\",\"bar_cents\":500,") != NULL);
}

static void t_an_open_night_is_not_final_and_no_record_is_unknown(ctest_t *test) {
    uint32_t bytes = 0;
    mix_views_bar_read read = asking(stock_night(), NIGHT, 40);
    read.bar_cents = 1750;
    read.open = true;
    CHECK(test, collect(&read, &bytes));
    CHECK(test, strstr(written(bytes), "\"final\":false,\"sold\":\"known\",") != NULL);
    read.money_unknown = true;
    CHECK(test, collect(&read, &bytes));
    CHECK(test, strstr(written(bytes), "\"sold\":\"unknown\",") != NULL && strstr(written(bytes), "\"groups\":[],\"products\":[]}") != NULL);
}

static void sell_many(mix_sales_book **book) {
    static char inventory[MANY][8];
    static char names[MANY][8];
    static mix_kit_line lines[MANY];
    *book = stock_menu();
    for (uint32_t index = 0; index < MANY; index++) {
        inventory[index][0] = '3';
        inventory[index][1] = (char)('0' + index / 10);
        inventory[index][2] = (char)('0' + index % 10);
        names[index][0] = 'G';
        names[index][1] = inventory[index][1];
        names[index][2] = inventory[index][2];
        kit_category(FIRST_GROUP + index, names[index]);
        kit_item(inventory[index], FIRST_POS + index, FIRST_GROUP + index);
        lines[index] = (mix_kit_line){inventory[index], 1500, index == 40u ? 1 : 100, 0};
        views_sell(&(views_receipt){.receipt = 100 + index, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL,
                                    .count = 1, .lines = &lines[index]});
    }
}

static void t_more_groups_than_asked_end_in_other_groups(ctest_t *test) {
    mix_sales_book *book = NULL;
    sell_many(&book);
    const char *text = bar(book, 4001, 40);
    CHECK(test, strstr(text, "{\"name\":\"G39\",\"cents\":100}],\"products\":") != NULL && strstr(text, "\"other_groups_cents\":1,") != NULL);
    CHECK(test, strstr(text, "\"sold_milli\":1500,") != NULL && strstr(text, "\"bar_cents\":4001,\"receipts_cents\":4001,") != NULL);
    CHECK(test, strstr(bar(book, 4001, 2), "\"groups\":[{\"name\":\"G00\",\"cents\":100},{\"name\":\"G01\",\"cents\":100}],") != NULL &&
                strstr(bar(book, 4001, 2), "\"other_groups_cents\":3801,") != NULL);
}

static void t_more_products_than_asked_end_in_other_products(ctest_t *test) {
    mix_sales_book *book = NULL;
    sell_many(&book);
    const char *text = bar(book, 4001, 2);
    CHECK(test, strstr(text, "\"other_products_cents\":3801,\"other_products_milli\":58500,") != NULL);
    text = strstr(text, "\"products\":[");
    CHECK(test, text != NULL && strstr(text, "\"cents\":100,\"name\":null},{") != NULL && strstr(text, "\"cents\":100,\"name\":null}]}") != NULL);
}

static void t_equal_amounts_go_by_name_and_groups_by_amount_first(ctest_t *test) {
    static const mix_kit_line both[] = {{"1002", 1000, 500, 0}, {"1001", 1000, 500, 0}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 1, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL,
                                .count = 2, .lines = both});
    CHECK(test, strstr(bar(book, 1000, 40),
                "\"groups\":[{\"name\":\"Beer\",\"cents\":500},{\"name\":\"Spirits\",\"cents\":500}],\"products\":[{\"name\":\"Lager\",") != NULL);
}

static bool taken(const mix_sales_book *book, int32_t night, uint32_t most) {
    uint32_t bytes = 0;
    mix_views_bar_read read = asking(book, night, most);
    return collect(&read, &bytes) && bytes > 0u;
}

static void t_bad_asks_are_refused(ctest_t *test) {
    uint32_t bytes = 0;
    mix_sales_book *book = stock_night();
    mix_views_bar_read read = asking(book, NIGHT, 1);
    CHECK(test, !taken(NULL, NIGHT, 40) && !taken(book, 10956, 40) && !taken(book, 47482, 40));
    CHECK(test, !taken(book, NIGHT, 41) && !taken(book, NIGHT, 0));
    CHECK(test, !mix_views_bar_collect(&read, place, 8, &bytes) && bytes == 0u);
    CHECK(test, taken(book, 10957, 40) && taken(book, 47481, 40));
}

static void t_a_figure_past_what_a_screen_reckons_is_refused(ctest_t *test) {
    CHECK_EQ_STR(test, bar(stock_night(), INT64_MIN, 40), "not written");
    CHECK_EQ_STR(test, bar(stock_night(), INT64_MAX, 40), "not written");
}

static int64_t fact(const char *facts, const char *name) {
    const char *found = strstr(facts, name);
    return found == NULL ? INT64_MIN : strtoll(found + strlen(name), NULL, 10);
}

static uint32_t drawn(uint32_t *seed, uint32_t most) {
    *seed = *seed * 1664525U + 1013904223U;
    return (*seed >> 8) % (most + 1U);
}

static bool tells(const char *text, const char *before, int64_t cents, const char *after) {
    char wanted[160];
    (void)snprintf(wanted, sizeof wanted, "%s%lld.%02lld%s", before, (long long)(cents / 100), (long long)(cents % 100), after);
    return strstr(text, wanted) != NULL;
}

static bool tells_sold(const char *text, const char *name, int64_t sold_milli, int64_t cents) {
    char before[96];
    (void)snprintf(before, sizeof before, "%s %lld for ", name, (long long)(sold_milli / 1000));
    return sold_milli % 1000 == 0 && tells(text, before, cents, " EUR");
}

static mix_sales_book *a_bar_night_of(uint32_t *seed) {
    mix_sales_book *book = stock_menu();
    for (uint32_t receipt = 0; receipt < SAME_RECEIPTS; receipt++) {
        const int32_t lagers = 1 + (int32_t)drawn(seed, 4);
        const int32_t rums = 1 + (int32_t)drawn(seed, 3);
        const mix_kit_line lines[] = {{"1001", lagers * 1000, lagers * (int32_t)(400 + drawn(seed, 99)), 0},
                                      {"1002", rums * 1000, rums * (int32_t)(700 + drawn(seed, 99)), 0}};
        views_sell(&(views_receipt){.receipt = 200 + receipt, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_BAR,
                                    .status = MIX_STATUS_NORMAL, .count = 1 + (uint8_t)drawn(seed, 1), .lines = lines});
        if (drawn(seed, 2) == 0) row_of(book, 200 + receipt)->total_cents -= 150;
    }
    return book;
}

static void t_the_facts_and_the_tools_tell_the_same_amounts(ctest_t *test) {
    static const char *const names[] = {"Lager", "Rum"};
    static const char *const groups[] = {"Beer", "Spirits"};
    uint32_t seed = 29;
    for (uint32_t night = 0; night < SAME_NIGHTS; night++) {
        static char products[JSON_BYTES];
        mix_sales_book *book = a_bar_night_of(&seed);
        const char *facts = bar(book, 0, 40);
        (void)snprintf(products, sizeof products, "%s", views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text);
        const char *categories = views_ask(book, MIX_TOOL_CATEGORIES, "{\"date\":\"2026-01-09\"}").text;
        const int64_t discount = fact(facts, "\"discount_cents\":");
        CHECK(test, tells(products, ", bar income ", fact(facts, "\"receipts_cents\":"), " EUR\n"));
        CHECK(test, discount == 0 ? strstr(products, "Discounts") == NULL : tells(products, "Discounts: ", discount, " EUR on "));
        for (size_t index = 0; index < 2; index++) {
            char wanted[64];
            (void)snprintf(wanted, sizeof wanted, "{\"name\":\"%s\",\"sold_milli\":", names[index]);
            const char *row = strstr(facts, wanted);
            CHECK_EQ_U64(test, row == NULL, strstr(products, names[index]) == NULL);
            if (row == NULL) continue;
            (void)snprintf(wanted, sizeof wanted, "%s:", names[index]);
            CHECK(test, tells_sold(products, wanted, fact(row, "\"sold_milli\":"), fact(row, "\"cents\":")));
            (void)snprintf(wanted, sizeof wanted, "{\"name\":\"%s\",\"cents\":", groups[index]);
            CHECK(test, tells_sold(categories, groups[index], fact(row, "\"sold_milli\":"), fact(facts, wanted)));
        }
    }
}

CTEST_SUITE("mix_views_sheet", {"the_facts_and_the_tools_tell_the_same_amounts", t_the_facts_and_the_tools_tell_the_same_amounts},
            {"the_table_holds_facts_and_all_but_the_night_is_money", t_the_table_holds_facts_and_all_but_the_night_is_money},
            {"the_bar_of_a_night_counts_only_normal_bar_receipts", t_the_bar_of_a_night_counts_only_normal_bar_receipts},
            {"what_money_has_and_what_the_receipts_have_stand_apart", t_what_money_has_and_what_the_receipts_have_stand_apart},
            {"discounts_surcharges_refunds_and_lost_lines_are_gaps", t_discounts_surcharges_refunds_and_lost_lines_are_gaps},
            {"a_void_receipt_and_a_void_line_count_nowhere", t_a_void_receipt_and_a_void_line_count_nowhere},
            {"door_receipts_alone_sold_nothing_at_bar", t_door_receipts_alone_say_the_bar_sold_nothing},
            {"a_night_with_no_lines_says_that_and_nothing_else", t_a_night_with_no_lines_says_that_and_nothing_else},
            {"more_groups_than_asked_end_in_other_groups", t_more_groups_than_asked_end_in_other_groups},
            {"more_products_than_asked_end_in_other_products", t_more_products_than_asked_end_in_other_products},
            {"equal_amounts_go_by_name_and_groups_by_amount_first", t_equal_amounts_go_by_name_and_groups_by_amount_first},
            {"an_open_night_is_not_final", t_an_open_night_is_not_final_and_no_record_is_unknown},
            {"bad_asks_are_refused", t_bad_asks_are_refused},
            {"a_figure_past_what_a_screen_reckons", t_a_figure_past_what_a_screen_reckons_is_refused})
