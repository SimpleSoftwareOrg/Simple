#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

enum { PLACE_BYTES = ROWS_TAIL_MAX, JSON_BYTES = 32768, WORD_BYTES = 256, MANY = 41, FIRST_GROUP = 100, FIRST_POS = 900 };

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

static void t_the_table_is_sound_and_all_but_the_night_is_money(ctest_t *test) {
    CHECK(test, rows_table_sound(&mix_views_bar_table) && rows_table_told(&mix_views_bar_table));
    for (uint32_t index = 0; index < mix_views_bar_table.column_count; index++) {
        const rows_field *column = &mix_views_bar_table.columns[index];
        CHECK(test, column->class == (strcmp(column->name, "id") == 0 ? ROWS_CLASS_OPEN : ROWS_CLASS_MONEY));
    }
}

static void t_the_bar_of_a_night_counts_only_normal_bar_receipts(ctest_t *test) {
    CHECK_EQ_STR(test, bar(stock_night(), 1750, 40),
                 "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":[],\"lines\":["
                 "{\"name\":\"Beer\",\"count_words\":\"\",\"amount\":900}" ","
                 "{\"name\":\"Spirits\",\"count_words\":\"\",\"amount\":600}" "," "{\"name\":\"No group\",\"count_words\":\"\",\"amount\":250}"
                 "],\"totals\":[" "{\"name\":\"Together\",\"amount\":1750}" "],\"best\":[{\"name\":\"Best sellers\",\"sellers\":["
                 "{\"name\":\"Lager\",\"count_words\":\"2 sold\",\"amount\":900}" ","
                 "{\"name\":\"Rum\",\"count_words\":\"1 sold\",\"amount\":600}" ","
                 "{\"name\":\"inventory 7777\",\"count_words\":\"1 sold\",\"amount\":250}" "]}]}");
}

static void t_what_money_has_more_or_less_is_not_broken_down(ctest_t *test) {
    CHECK(test, strstr(bar(stock_night(), 2000, 40), "{\"name\":\"Not broken down\",\"count_words\":\"\",\"amount\":250}" "]") != NULL);
    CHECK(test, strstr(bar(stock_night(), 1700, 40), "{\"name\":\"More sold than Money has\",\"count_words\":\"\",\"amount\":-50}" "]") != NULL);
}

static void t_discounts_surcharges_refunds_and_lost_lines_are_gaps(ctest_t *test) {
    mix_sales_book *book = stock_night();
    row_of(book, 41)->total_cents = 850;
    row_of(book, 46)->total_cents = 300;
    CHECK(test, strstr(bar(book, 1050, 40), "{\"name\":\"Discounts\",\"count_words\":\"\",\"amount\":-750}" ","
                 "{\"name\":\"Receipts above their lines\",\"count_words\":\"\",\"amount\":50}"
                                           "],\"totals\":[" "{\"name\":\"Together\",\"amount\":1050}" "]") != NULL);
    row_of(book, 46)->kind = MIX_KIND_REFUND;
    row_of(book, 46)->total_cents = 200;
    CHECK(test, strstr(bar(book, 950, 40), "{\"name\":\"Receipts above their lines\",\"count_words\":\"\",\"amount\":-50}" "]") != NULL);
    row_of(book, 41)->line_first = book->lines_written;
    CHECK(test, strstr(bar(book, 950, 40), "{\"name\":\"Receipts above their lines\",\"count_words\":\"\",\"amount\":-50}" ","
                 "{\"name\":\"Not broken down\",\"count_words\":\"\",\"amount\":750}" "]") != NULL);
}

static void t_a_void_receipt_and_a_void_line_count_nowhere(ctest_t *test) {
    static const mix_kit_line with_void[] = {{"1001", 1000, 450, 0}, {"1002", 1000, 600, MIX_KEPT_VOID}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 7, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL,
                                .count = 2, .lines = with_void});
    views_sell(&(views_receipt){.receipt = 8, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_DELETED,
                                .count = 1, .lines = three_lagers});
    row_of(book, 7)->total_cents = 450;
    CHECK_EQ_STR(test, bar(book, 450, 40),
                 "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":[],\"lines\":["
                 "{\"name\":\"Beer\",\"count_words\":\"\",\"amount\":450}"
                 "],\"totals\":[" "{\"name\":\"Together\",\"amount\":450}" "],\"best\":[{\"name\":\"Best sellers\",\"sellers\":["
                 "{\"name\":\"Lager\",\"count_words\":\"1 sold\",\"amount\":450}" "]}]}");
}

static void t_a_night_with_no_lines_says_that_and_nothing_else(ctest_t *test) {
    static const char only[] = "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":[{\"text\":\"What was sold is not known "
                               "for this night.\"}],\"lines\":[],\"totals\":[],\"best\":[]}";
    mix_sales_book *book = stock_menu();
    CHECK_EQ_STR(test, bar(book, 0, 40), only);
    kit_money(5, NIGHT, 1200, 0);
    CHECK_EQ_STR(test, bar(book, 1200, 40), only);
}

static void t_door_receipts_alone_say_the_bar_sold_nothing(ctest_t *test) {
    static const char only[] = "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":[{\"text\":\"Nothing was sold at "
                               "the bar.\"}],\"lines\":[],\"totals\":[],\"best\":[]}";
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 9, .night = NIGHT, .reg = MIX_REG_DOOR, .status = MIX_STATUS_NORMAL,
                                .count = 1, .lines = three_lagers});
    CHECK_EQ_STR(test, bar(book, 0, 40), only);
    CHECK(test, strstr(bar(book, 500, 40), "is not known") != NULL);
}

static void t_an_open_night_says_so_far_and_no_record_is_unknown(ctest_t *test) {
    uint32_t bytes = 0;
    mix_views_bar_read read = asking(stock_night(), NIGHT, 40);
    read.bar_cents = 1750;
    read.open = true;
    CHECK(test, collect(&read, &bytes));
    CHECK(test, strstr(written(bytes), "\"words\":[{\"text\":\"So far\"}],\"lines\":[{") != NULL);
    read.money_unknown = true;
    CHECK(test, collect(&read, &bytes));
    CHECK(test, strstr(written(bytes), "\"lines\":[],") != NULL && strstr(written(bytes), "is not known") != NULL);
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
    CHECK(test, strstr(text, "{\"name\":\"G39\",\"count_words\":\"\",\"amount\":100}" ","
                 "{\"name\":\"Other groups\",\"count_words\":\"\",\"amount\":1}" "]") != NULL);
    CHECK(test, strstr(text, "\"count_words\":\"1.50 sold\"") != NULL && strstr(text, "Not broken down") == NULL);
    CHECK(test, strstr(bar(book, 4001, 2), "{\"name\":\"G00\",\"count_words\":\"\",\"amount\":100}" ","
                 "{\"name\":\"G01\",\"count_words\":\"\",\"amount\":100}" "," "{\"name\":\"Other groups\",\"count_words\":\"\",\"amount\":3801}"
                 "]") != NULL);
}

static int64_t sum_of_amounts(const char *from, const char *end) {
    int64_t total = 0;
    while (from != NULL && (from = strstr(from, "\"amount\":")) != NULL && from < end) {
        int64_t value = 0;
        for (from += strlen("\"amount\":"); *from >= '0' && *from <= '9'; from++) value = value * 10 + (*from - '0');
        total += value;
    }
    return total;
}

static void t_more_products_than_asked_end_in_other_products(ctest_t *test) {
    mix_sales_book *book = NULL;
    sell_many(&book);
    const char *text = bar(book, 4001, 2);
    CHECK(test, strstr(text, "{\"name\":\"Other products\",\"count_words\":\"58.50 sold\",\"amount\":3801}" "]}]}") != NULL);
    const char *lines = strstr(text, "\"lines\":[");
    const char *best = strstr(text, "Best sellers");
    CHECK(test, lines != NULL && best != NULL);
    CHECK_EQ_I64(test, sum_of_amounts(lines, strstr(lines, "\"totals\"")), 4001);
    CHECK_EQ_I64(test, sum_of_amounts(best, strchr(best, 0)), 4001);
}

static void t_equal_amounts_go_by_name_and_groups_by_amount_first(ctest_t *test) {
    static const mix_kit_line both[] = {{"1002", 1000, 500, 0}, {"1001", 1000, 500, 0}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 1, .night = NIGHT, .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL,
                                .count = 2, .lines = both});
    CHECK(test, strstr(bar(book, 1000, 40), "\"lines\":[" "{\"name\":\"Beer\",\"count_words\":\"\",\"amount\":500}" ","
                 "{\"name\":\"Spirits\",\"count_words\":\"\",\"amount\":500}" "],") != NULL);
    CHECK(test, strstr(bar(book, 1000, 40), "\"sellers\":[{\"name\":\"Lager\",") != NULL);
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

static void t_the_largest_figures_saturate(ctest_t *test) {
    CHECK(test, strstr(bar(stock_night(), INT64_MIN, 40), "\"More sold than Money has\"") != NULL);
    CHECK(test, strstr(bar(stock_night(), INT64_MAX, 40), "\"Not broken down\"") != NULL);
}

CTEST_SUITE("mix_views_sheet",
            {"the_table_is_sound_and_all_but_the_night_is_money", t_the_table_is_sound_and_all_but_the_night_is_money},
            {"the_bar_of_a_night_counts_only_normal_bar_receipts", t_the_bar_of_a_night_counts_only_normal_bar_receipts},
            {"what_money_has_more_or_less_is_not_broken_down", t_what_money_has_more_or_less_is_not_broken_down},
            {"discounts_surcharges_refunds_and_lost_lines_are_gaps", t_discounts_surcharges_refunds_and_lost_lines_are_gaps},
            {"a_void_receipt_and_a_void_line_count_nowhere", t_a_void_receipt_and_a_void_line_count_nowhere},
            {"door_receipts_alone_sold_nothing_at_bar", t_door_receipts_alone_say_the_bar_sold_nothing},
            {"a_night_with_no_lines_says_that_and_nothing_else", t_a_night_with_no_lines_says_that_and_nothing_else},
            {"more_groups_than_asked_end_in_other_groups", t_more_groups_than_asked_end_in_other_groups},
            {"more_products_than_asked_end_in_other_products", t_more_products_than_asked_end_in_other_products},
            {"equal_amounts_go_by_name_and_groups_by_amount_first", t_equal_amounts_go_by_name_and_groups_by_amount_first},
            {"an_open_night_says_so_far", t_an_open_night_says_so_far_and_no_record_is_unknown},
            {"bad_asks_are_refused", t_bad_asks_are_refused},
            {"the_largest_figures_saturate", t_the_largest_figures_saturate})
