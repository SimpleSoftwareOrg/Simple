#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { PLACE_BYTES = ROWS_TAIL_MAX, JSON_BYTES = 32768, WORD_BYTES = 256, PRICES = 41 };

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
                 "{\"id\":\"2026-01-09\",\"tickets\":[{\"name\":\"Entry late 15.00 \xe2\x82\xac\",\"count_words\":\"1\",\"amount\":1500},"
                 "{\"name\":\"Entry early 6.00 \xe2\x82\xac\",\"count_words\":\"2\",\"amount\":1200}],"
                 "\"gaps\":[{\"name\":\"Not from tickets\",\"amount\":400}],"
                 "\"counts\":[{\"name\":\"Free entries\",\"count_words\":\"1\"},{\"name\":\"Visitors\",\"count_words\":\"4\"}],"
                 "\"notes\":[{\"text\":\"No price scheme is set, so each ticket counts as one visitor.\"}]}");
}

static void t_an_open_scheme_gives_a_range_and_no_note(ctest_t *test) {
    mix_sales_book *book = a_night();
    a_scheme(1, 2);
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "{\"name\":\"Visitors\",\"count_words\":\"4 to 5\"}],\"notes\":[]}") != NULL);
}

static void t_bar_tickets_are_said_and_not_counted(ctest_t *test) {
    mix_sales_book *book = a_night();
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "{\"text\":\"Entry tickets sold at the bar: 4, 40.00 \xe2\x82\xac, counted under Bar.\"}") != NULL);
    CHECK(test, strstr(text, "{\"name\":\"Visitors\",\"count_words\":\"4\"}") != NULL);
}

static void t_discounts_surcharges_refunds_and_lost_lines_are_gaps(ctest_t *test) {
    mix_sales_book *book = a_night();
    row_of(book, 1)->total_cents = 800;
    row_of(book, 2)->total_cents = 1600;
    CHECK(test, strstr(door(book, 2500), "{\"name\":\"Discounts\",\"amount\":-800},"
                                         "{\"name\":\"Receipts above their lines\",\"amount\":100},"
                                         "{\"name\":\"Not broken down\",\"amount\":100}]") != NULL);
    row_of(book, 2)->kind = MIX_KIND_REFUND;
    row_of(book, 2)->total_cents = 1400;
    CHECK(test, strstr(door(book, 2200), "{\"name\":\"Receipts above their lines\",\"amount\":-100}],") != NULL);
    row_of(book, 1)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 2200), "{\"name\":\"Not broken down\",\"amount\":800}]") != NULL);
}

static void t_a_night_with_no_lines_says_so_and_keeps_the_sum(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    kit_money(5, NIGHT, 900, 0);
    CHECK_EQ_STR(test, door(book, 900),
                 "{\"id\":\"2026-01-09\",\"tickets\":[],\"gaps\":[{\"name\":\"Not broken down\",\"amount\":900}],\"counts\":[],"
                 "\"notes\":[{\"text\":\"What was sold is not known for this night.\"}]}");
    CHECK(test, strstr(door(book, 0), "\"tickets\":[],\"gaps\":[],\"counts\":[],") != NULL);
}

static void t_more_than_forty_prices_end_in_other_tickets(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    for (uint32_t index = 0; index < PRICES; index++) {
        mix_kit_line line = {"2001", 1000, (int32_t)(5000 - index * 100), 0};
        sell((attend_receipt){.receipt = 100 + index, .lines = &line, .count = 1});
    }
    const char *text = door(book, 123000);
    CHECK(test, strstr(text, "{\"name\":\"Other tickets\",\"count_words\":\"1\",\"amount\":1000}],\"gaps\":[],") != NULL);
    CHECK(test, strstr(text, "\"tickets\":[{\"name\":\"Entry early 50.00 \xe2\x82\xac\",") != NULL);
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
    CHECK(test, strstr(door(book, INT64_MIN), "\"Not broken down\"") != NULL);
}

CTEST_SUITE("mix_attend_door",
            {"the_table_is_sound_and_all_but_the_night_is_money", t_the_table_is_sound_and_all_but_the_night_is_money},
            {"the_door_of_a_night", t_the_door_of_a_night},
            {"an_open_scheme_gives_a_range_and_no_note", t_an_open_scheme_gives_a_range_and_no_note},
            {"bar_tickets_are_said_and_not_counted", t_bar_tickets_are_said_and_not_counted},
            {"discounts_surcharges_refunds_and_lost_lines_are_gaps", t_discounts_surcharges_refunds_and_lost_lines_are_gaps},
            {"a_night_with_no_lines_says_so_and_keeps_the_sum", t_a_night_with_no_lines_says_so_and_keeps_the_sum},
            {"more_than_forty_prices_end_in_other_tickets", t_more_than_forty_prices_end_in_other_tickets},
            {"equal_money_keeps_the_menu_order", t_equal_money_keeps_the_menu_order},
            {"bad_asks_are_refused", t_bad_asks_are_refused})
