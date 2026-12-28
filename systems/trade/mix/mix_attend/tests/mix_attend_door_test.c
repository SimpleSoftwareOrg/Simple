#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { PLACE_BYTES = ROWS_TAIL_MAX, JSON_BYTES = 32768, WORD_BYTES = 256, PRICES = 41, MANY_PRICES = 300 };

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
static unsigned char place[PLACE_BYTES];
static char json[JSON_BYTES];
static char word[WORD_BYTES];
static mix_attend_door_scratch sheet_scratch;
static mix_attend_book entries;
static mix_scheme_book schemes;

static const mix_kit_line two_early_and_beer[] = {{"2001", 2000, 1200, 0}, {"1001", 1000, 400, 0}};
static const mix_kit_line a_late[] = {{"2002", 1000, 1500, 0}};
static const mix_kit_line a_guest[] = {{"2003", 1000, 0, 0}};
static const mix_kit_line at_bar[] = {{"2002", 4000, 4000, 0}};

static core_str_t plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool collect(const mix_sales_book *book, int32_t night, int64_t door_cents, uint32_t *bytes) {
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .scratch = &sheet_scratch,
                                 .door_cents = door_cents, .night = night};
    return mix_attend_door_collect(&read, place, sizeof place, bytes);
}

static const char *door(const mix_sales_book *book, int64_t door_cents) {
    rows_words words = {.place = word, .capacity = sizeof word, .shown = plain, .broken = core_str_from_cstr("(broken)")};
    json_writer_t writer;
    core_buf_t buffer;
    rows_place row = {0};
    rows_data data;
    uint32_t bytes = 0;
    if (!collect(book, NIGHT, door_cents, &bytes)) return "refused";
    if (!rows_data_open(&data, place, bytes, &mix_attend_door_table)) return "not opened";
    if (!core_buf_init(&buffer, json, sizeof json) || !json_w_init(&writer, &buffer)) return "no writer";
    while (rows_data_next(&data, &row)) {
        if (!rows_data_write(&data, row, &words, &writer)) return "not written";
    }
    return json_w_done(&writer) ? core_buf_cstr(&buffer) : "not done";
}

static bool holds(uint32_t bytes, const char *words) {
    size_t length = strlen(words);
    for (size_t offset = 0; offset + length <= bytes; offset++) {
        if (memcmp(place + offset, words, length) == 0) return true;
    }
    return false;
}

static void sell(attend_receipt receipt) {
    receipt.night = NIGHT;
    if (receipt.status == 0u) receipt.status = MIX_STATUS_NORMAL;
    if (receipt.reg == 0u) receipt.reg = MIX_REG_DOOR;
    attend_sell(&receipt);
}

static mix_sales_book *a_night(void) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    memset(&schemes, 0, sizeof schemes);
    sell((attend_receipt){.receipt = 1, .lines = two_early_and_beer, .count = 2});
    sell((attend_receipt){.receipt = 2, .lines = a_late, .count = 1});
    sell((attend_receipt){.receipt = 3, .lines = a_guest, .count = 1});
    sell((attend_receipt){.receipt = 4, .status = MIX_STATUS_DELETED, .lines = a_late, .count = 1});
    return book;
}

static mix_sales_row *row_of(mix_sales_book *book, uint32_t receipt) {
    for (uint32_t index = 0; index < MIX_SALES_ROWS; index++) {
        if (book->rows[index].receipt == receipt) return &book->rows[index];
    }
    return NULL;
}

static void a_scheme(uint8_t first_visitors, uint8_t second_visitors) {
    mix_scheme_entry *entry = &schemes.schemes[0];
    schemes.scheme_count = 1;
    entry->key.night = NIGHT;
    entry->key.count = 2;
    entry->rows[0] = (mix_scheme_row){.price_cents = 1500, .visitors = first_visitors};
    entry->rows[1] = (mix_scheme_row){.price_cents = 1500, .visitors = second_visitors};
}

static void t_the_table_is_sound_and_all_but_the_night_is_money(ctest_t *test) {
    CHECK(test, rows_table_sound(&mix_attend_door_table) && rows_table_told(&mix_attend_door_table));
    for (uint32_t index = 0; index < mix_attend_door_table.column_count; index++) {
        const rows_field *column = &mix_attend_door_table.columns[index];
        CHECK(test, column->class == (strcmp(column->name, "id") == 0 ? ROWS_CLASS_OPEN : ROWS_CLASS_MONEY));
    }
}

static void t_the_door_of_a_night(ctest_t *test) {
    CHECK_EQ_STR(test, door(a_night(), 3100),
                 "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":["
                 "{\"text\":\"No price scheme is set, so each ticket counts as one visitor.\"}"
                 "],\"lines\":[" "{\"name\":\"Entry late 15.00 \xe2\x82\xac\",\"count_words\":\"1 sold\",\"amount\":1500}" ","
                 "{\"name\":\"Entry early 6.00 \xe2\x82\xac\",\"count_words\":\"2 sold\",\"amount\":1200}" ","
                 "{\"name\":\"Not from tickets\",\"count_words\":\"\",\"amount\":400}"
                 "],\"counts\":[" "{\"name\":\"Free entries\",\"number\":\"1\"}" "," "{\"name\":\"Visitors\",\"number\":\"4\"}"
                 "],\"totals\":[{\"name\":\"Together\",\"amount\":3100}]}");
}

static void t_an_open_scheme_gives_a_range_and_no_note(ctest_t *test) {
    mix_sales_book *book = a_night();
    a_scheme(1, 2);
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "{\"name\":\"Visitors\",\"number\":\"4 to 5\"}") != NULL);
}

static const mix_kit_line at_other[] = {{"2001", 3000, 1800, 0}, {"2003", 1000, 0, 0}};

static bool the_tool_gives(const char *sheet) {
    static char visitors[WORD_BYTES];
    static char comps[WORD_BYTES];
    static char expected[WORD_BYTES * 3];
    const char *text = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text;
    const char *from = strstr(text, "night of 2026-01-09: ");
    const char *until = from == NULL ? NULL : strstr(from, " visitor");
    const char *first = until == NULL ? NULL : strstr(until, "paid, ");
    const char *last = first == NULL ? NULL : strstr(first, " comp");
    core_buf_t buffer;
    if (last == NULL || !core_buf_init(&buffer, expected, sizeof expected)) return false;
    from += strlen("night of 2026-01-09: ");
    first += strlen("paid, ");
    memcpy(visitors, from, (size_t)(until - from));
    visitors[until - from] = 0;
    memcpy(comps, first, (size_t)(last - first));
    comps[last - first] = 0;
    core_buf_put_str(&buffer, core_str_from_cstr("{\"name\":\"Free entries\",\"number\":\""));
    core_buf_put_str(&buffer, core_str_from_cstr(comps));
    core_buf_put_str(&buffer, core_str_from_cstr("\"},{\"name\":\"Visitors\",\"number\":\""));
    core_buf_put_str(&buffer, core_str_from_cstr(visitors));
    core_buf_put_str(&buffer, core_str_from_cstr("\"}"));
    return strstr(sheet, core_buf_cstr(&buffer)) != NULL;
}

static const char *door_with_the_tools_scheme(mix_sales_book *book) {
    static const mix_scheme_row either[2] = {{.who = "pair", .price_cents = 1500, .visitors = 2},
                                             {.who = "one", .price_cents = 1500, .visitors = 1}};
    const mix_scheme_book *folded = NULL;
    if (!attend_reset(book) || !attend_scheme(0, NIGHT, 0, either)) return "not folded";
    folded = attend_schemes();
    if (folded == NULL) return "no schemes";
    schemes = *folded;
    return door(book, 3100);
}

static void t_the_counts_are_the_attendance_tools_over_every_till(ctest_t *test) {
    mix_sales_book *book = a_night();
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    sell((attend_receipt){.receipt = 6, .reg = MIX_REG_OTHER, .lines = at_other, .count = 2});
    const char *text = door_with_the_tools_scheme(book);
    CHECK(test, the_tool_gives(text));
    CHECK(test, strstr(text, "{\"text\":\"Entry tickets sold at the bar: 4, 40.00 \xe2\x82\xac. The money is counted under "
                             "Bar.\"}") != NULL);
    CHECK(test, strstr(text, "{\"name\":\"Not from tickets\",\"count_words\":\"\",\"amount\":400}" "]") != NULL);
    CHECK(test, strstr(text, "{\"text\":\"Entry tickets sold at another till: 3, 18.00 \xe2\x82\xac. The money is counted "
                             "under Other tills.\"}") != NULL);
}

static void t_tickets_sold_only_at_the_bar_still_count(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    const char *text = door_with_the_tools_scheme(book);
    CHECK(test, the_tool_gives(text));
    CHECK(test, strstr(text, "{\"name\":\"Not broken down\",\"count_words\":\"\",\"amount\":3100}" "]") != NULL);
    CHECK(test, strstr(text, "What was sold is not known for this night.") != NULL);
}

static void t_receipts_without_lines_are_said_over_every_till(ctest_t *test) {
    mix_sales_book *book = a_night();
    CHECK(test, strstr(door(book, 3100), "can be more") == NULL);
    kit_money_at(50, 900, 1);
    CHECK(test, strstr(door(book, 3100), "{\"text\":\"1 receipt has no lines, so the visitors can be more.\"}") != NULL);
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    row_of(book, 5)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 3100), "{\"text\":\"2 receipts have no lines, so the visitors can be more.\"}") != NULL);
    for (uint32_t receipt = 1; receipt <= 4; receipt++) row_of(book, receipt)->line_first = book->lines_written;
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "\"words\":[" "{\"text\":\"What was sold is not known for this night.\"}" "],\"lines\":[") != NULL);
    CHECK(test, strstr(text, "can be more") == NULL);
}

static void t_no_free_entry_is_said_only_where_it_is_known(ctest_t *test) {
    static const mix_kit_line one[] = {{"2001", 1000, 600, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    sell((attend_receipt){.receipt = 9, .lines = one, .count = 1});
    CHECK(test, strstr(door(book, 600), "{\"name\":\"Free entries\",\"number\":\"0\"}") != NULL);
    kit_money_at(50, 900, 1);
    const char *text = door(book, 1500);
    CHECK(test, strstr(text, "Free entries") == NULL && strstr(text, "\"counts\":[{\"name\":\"Visitors\"") != NULL);
}

static bool fold_two_series(mix_sales_book *book) {
    static const mix_scheme_row pair[2] = {{.who = "pair", .price_cents = 1500, .visitors = 2},
                                           {.who = "man", .price_cents = 600, .visitors = 1}};
    const mix_scheme_book *folded = NULL;
    if (!attend_reset(book) || !attend_event(1, 7, NIGHT, "First") || !attend_event(2, 8, NIGHT, "Second")) return false;
    if (!attend_scheme(7, 0, 0, pair) || !attend_scheme(8, 0, 0, pair)) return false;
    folded = attend_schemes();
    if (folded == NULL) return false;
    schemes = *folded;
    return true;
}

static void t_two_events_with_schemes_are_said(ctest_t *test) {
    mix_sales_book *book = a_night();
    CHECK(test, fold_two_series(book));
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "Two events with their own price schemes: each ticket counts as 1 visitor until this night has a "
                             "scheme.") != NULL);
    CHECK(test, strstr(text, "No price scheme is set") == NULL && the_tool_gives(text));
}

static void t_an_unnamed_product_shows_its_inventory_number(ctest_t *test) {
    static const mix_kit_line unnamed[] = {{"2009", 1000, 500, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    kit_item("2009", 709, ENTRY_GROUP);
    sell((attend_receipt){.receipt = 9, .lines = unnamed, .count = 1});
    CHECK(test, strstr(door(book, 500), "{\"name\":\"inventory 2009 5.00 \xe2\x82\xac\",") != NULL);
}

static void t_past_the_kept_prices_the_rest_is_other_tickets(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    int64_t total = 0;
    int64_t listed = 0;
    char expected[WORD_BYTES];
    core_buf_t buffer;
    memset(&schemes, 0, sizeof schemes);
    for (uint32_t index = 0; index < MANY_PRICES; index++) {
        mix_kit_line line = {"2001", 1000, (int32_t)(100 + index), 0};
        total += line.line_cents;
        if (index >= MIX_ATTEND_SHEET_PRICES - MIX_ATTEND_SHEET_TICKETS && index < MIX_ATTEND_SHEET_PRICES) listed += line.line_cents;
        sell((attend_receipt){.receipt = 100 + index, .lines = &line, .count = 1});
    }
    CHECK(test, core_buf_init(&buffer, expected, sizeof expected));
    core_buf_put_str(&buffer, core_str_from_cstr("{\"name\":\"Other tickets\",\"count_words\":\""));
    core_buf_put_u64(&buffer, MANY_PRICES - MIX_ATTEND_SHEET_TICKETS);
    core_buf_put_str(&buffer, core_str_from_cstr(" sold\",\"amount\":"));
    core_buf_put_u64(&buffer, (uint64_t)(total - listed));
    core_buf_put_str(&buffer, core_str_from_cstr("}],\"counts\":[{\"name\":\"Free entries\""));
    const char *text = door(book, total);
    CHECK(test, strstr(text, core_buf_cstr(&buffer)) != NULL);
    CHECK(test, strstr(text, "\"lines\":[{\"name\":\"Entry early 3.55 \xe2\x82\xac\",") != NULL);
    CHECK(test, strstr(text, "Not broken down") == NULL);
}

static void t_discounts_surcharges_refunds_and_lost_lines_are_gaps(ctest_t *test) {
    mix_sales_book *book = a_night();
    row_of(book, 1)->total_cents = 800;
    row_of(book, 2)->total_cents = 1600;
    CHECK(test, strstr(door(book, 2500), "{\"name\":\"Discounts\",\"count_words\":\"\",\"amount\":-800}" ","
                 "{\"name\":\"Receipts above their lines\",\"count_words\":\"\",\"amount\":100}" ","
                                         "{\"name\":\"Not broken down\",\"count_words\":\"\",\"amount\":100}" "]") != NULL);
    row_of(book, 2)->kind = MIX_KIND_REFUND;
    row_of(book, 2)->total_cents = 1400;
    CHECK(test, strstr(door(book, 2200), "{\"name\":\"Receipts above their lines\",\"count_words\":\"\",\"amount\":-100}" "]") != NULL);
    row_of(book, 1)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 2200), "{\"name\":\"Not broken down\",\"count_words\":\"\",\"amount\":800}" "]") != NULL);
}

static void t_a_night_with_no_lines_says_that_and_nothing_else(ctest_t *test) {
    static const char only[] = "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":["
                               "{\"text\":\"What was sold is not known for this night.\"}" "],\"lines\":[],\"counts\":[],\"totals\":[]}";
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    CHECK_EQ_STR(test, door(book, 0), only);
    kit_money_at(5, 900, 1);
    CHECK_EQ_STR(test, door(book, 900), only);
    CHECK_EQ_STR(test, door(book, 0), only);
}

static void t_a_night_without_a_door_says_that_none_were_sold(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    memset(&schemes, 0, sizeof schemes);
    static const mix_kit_line drink[] = {{"1001", 1000, 400, 0}};
    sell((attend_receipt){.receipt = 7, .reg = MIX_REG_BAR, .lines = drink, .count = 1});
    CHECK_EQ_STR(test, door(book, 0),
                 "{\"id\":\"2026-01-09\",\"day_words\":\"Fri 9 Jan\",\"words\":[" "{\"text\":\"No tickets were sold.\"}"
                 "],\"lines\":[],\"counts\":[],\"totals\":[]}");
    CHECK(test, strstr(door(book, 500), "What was sold is not known for this night.") != NULL);
    CHECK(test, strstr(door(book, 500), "No tickets were sold.") == NULL);
}

static void t_an_open_night_says_so_far_and_no_record_is_unknown(ctest_t *test) {
    uint32_t bytes = 0;
    mix_sales_book *book = a_night();
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .scratch = &sheet_scratch,
                                 .door_cents = 3100, .night = NIGHT, .open = true};
    CHECK(test, mix_attend_door_collect(&read, place, sizeof place, &bytes));
    CHECK(test, holds(bytes, "So far") && holds(bytes, "Together"));
    read.money_unknown = true;
    CHECK(test, mix_attend_door_collect(&read, place, sizeof place, &bytes));
    CHECK(test, holds(bytes, "What was sold is not known") && !holds(bytes, "So far") && !holds(bytes, "Together"));
}

static void t_more_than_forty_prices_end_in_other_tickets(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    for (uint32_t index = 0; index < PRICES; index++) {
        mix_kit_line line = {"2001", 1000, (int32_t)(5000 - index * 100), 0};
        sell((attend_receipt){.receipt = 100 + index, .lines = &line, .count = 1});
    }
    const char *text = door(book, 123000);
    CHECK(test, strstr(text, "{\"name\":\"Other tickets\",\"count_words\":\"1 sold\",\"amount\":1000}" "],\"counts\":[{\"name\":\"Free entries\"") != NULL);
    CHECK(test, strstr(text, "\"lines\":[{\"name\":\"Entry early 50.00 \xe2\x82\xac\",") != NULL);
}

static void t_equal_money_keeps_the_menu_order(ctest_t *test) {
    static const mix_kit_line both[] = {{"2002", 1000, 700, 0}, {"2001", 1000, 700, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    sell((attend_receipt){.receipt = 9, .lines = both, .count = 2});
    const char *text = door(book, 1400);
    const char *early = strstr(text, "Entry early");
    CHECK(test, early != NULL && strstr(early, "Entry late") != NULL);
}

static void t_bad_asks_are_refused(ctest_t *test) {
    uint32_t bytes = 0;
    mix_sales_book *book = a_night();
    CHECK(test, !collect(NULL, NIGHT, 0, &bytes) && !collect(book, 10956, 0, &bytes) && !collect(book, 47482, 0, &bytes));
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .scratch = &sheet_scratch, .night = NIGHT};
    CHECK(test, !mix_attend_door_collect(&read, place, 8, &bytes) && bytes == 0u);
    CHECK(test, collect(book, 10957, 0, &bytes) && collect(book, 47481, 0, &bytes));
    CHECK(test, strstr(door(book, INT64_MIN), "\"More sold than Money has\"") != NULL);
}

CTEST_SUITE("mix_attend_door",
            {"the_table_is_sound_and_all_but_the_night_is_money", t_the_table_is_sound_and_all_but_the_night_is_money},
            {"the_door_of_a_night", t_the_door_of_a_night},
            {"an_open_scheme_gives_a_range_and_no_note", t_an_open_scheme_gives_a_range_and_no_note},
            {"the_counts_are_the_attendance_tools_over_every_till", t_the_counts_are_the_attendance_tools_over_every_till},
            {"tickets_sold_only_at_the_bar_still_count", t_tickets_sold_only_at_the_bar_still_count},
            {"receipts_without_lines_are_said_over_every_till", t_receipts_without_lines_are_said_over_every_till},
            {"no_free_entry_only_where_known", t_no_free_entry_is_said_only_where_it_is_known},
            {"two_events_with_schemes_are_said", t_two_events_with_schemes_are_said},
            {"an_unnamed_product_shows_its_inventory_number", t_an_unnamed_product_shows_its_inventory_number},
            {"past_the_kept_prices_the_rest_is_other_tickets", t_past_the_kept_prices_the_rest_is_other_tickets},
            {"discounts_surcharges_refunds_and_lost_lines_are_gaps", t_discounts_surcharges_refunds_and_lost_lines_are_gaps},
            {"a_night_with_no_lines_says_that_and_nothing_else", t_a_night_with_no_lines_says_that_and_nothing_else},
            {"a_night_without_a_door_says_that_none_were_sold", t_a_night_without_a_door_says_that_none_were_sold},
            {"an_open_night_says_so_far", t_an_open_night_says_so_far_and_no_record_is_unknown},
            {"more_than_forty_prices_end_in_other_tickets", t_more_than_forty_prices_end_in_other_tickets},
            {"equal_money_keeps_the_menu_order", t_equal_money_keeps_the_menu_order},
            {"bad_asks_are_refused", t_bad_asks_are_refused})
