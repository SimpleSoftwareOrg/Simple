#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { PLACE_BYTES = ROWS_TAIL_MAX, JSON_BYTES = 32768, WORD_BYTES = 256, PRICES = 41, MANY_PRICES = 300, SAME_NIGHTS = 40, SAME_RECEIPTS = 5 };

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
static unsigned char place[PLACE_BYTES];
static char json[JSON_BYTES];
static char word[WORD_BYTES];
static mix_attend_door_scratch sheet_scratch;
static mix_attend_book entries;
static mix_scheme_book schemes;
static mix_free_book free_book;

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
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                                 .scratch = &sheet_scratch, .door_cents = door_cents, .night = night};
    return mix_attend_door_collect(&read, place, sizeof place, bytes);
}

static const char *sheet(uint32_t bytes) {
    rows_words words = {.place = word, .capacity = sizeof word, .shown = plain, .broken = core_str_from_cstr("(broken)")};
    json_writer_t writer;
    core_buf_t buffer;
    rows_place row = {0};
    rows_data data;
    if (!rows_data_open(&data, place, bytes, &mix_attend_door_table)) return "not opened";
    if (!core_buf_init(&buffer, json, sizeof json) || !json_w_init(&writer, &buffer)) return "no writer";
    while (rows_data_next(&data, &row)) {
        if (!rows_data_write(&data, row, &words, &writer)) return "not written";
    }
    return json_w_done(&writer) ? core_buf_cstr(&buffer) : "not done";
}

static const char *door(const mix_sales_book *book, int64_t door_cents) {
    uint32_t bytes = 0;
    return collect(book, NIGHT, door_cents, &bytes) ? sheet(bytes) : "refused";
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
    memset(&free_book, 0, sizeof free_book);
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

static void t_the_table_holds_facts_and_all_but_the_night_is_money(ctest_t *test) {
    CHECK(test, rows_table_sound(&mix_attend_door_table) && rows_table_facts(&mix_attend_door_table));
    for (uint32_t index = 0; index < mix_attend_door_table.column_count; index++) {
        const rows_field *column = &mix_attend_door_table.columns[index];
        CHECK(test, column->class == (strcmp(column->name, "id") == 0 ? ROWS_CLASS_OPEN : ROWS_CLASS_MONEY));
    }
}

static void t_the_door_of_a_night(ctest_t *test) {
    CHECK_EQ_STR(test, door(a_night(), 3100),
                 "{\"id\":\"2026-01-09\",\"night_day\":20462,\"final\":true,\"sold\":\"known\",\"door_cents\":3100,\"has_lines\":true,"
                 "\"receipts_cents\":3100,\"not_tickets_cents\":400,\"discount_cents\":0,\"above_cents\":0,\"hand_free\":0,"
                 "\"free_milli\":1000,\"free_most_milli\":1000,"
                 "\"visitors_milli\":4000,\"visitors_most_milli\":4000,\"scheme\":\"none\",\"no_lines_count\":0,\"at_bar_cents\":0,\"at_bar_milli\":0,"
                 "\"at_till_cents\":0,\"at_till_milli\":0,\"other_tickets_cents\":null,\"other_tickets_milli\":null,\"hand_free_reason\":null,"
                 "\"tickets\":[{\"name\":\"Entry late\",\"unit_cents\":1500,\"sold_milli\":1000,\"cents\":1500,\"inventory\":null},"
                 "{\"name\":\"Entry early\",\"unit_cents\":600,\"sold_milli\":2000,\"cents\":1200,\"inventory\":null}]}");
}

static void t_an_open_scheme_gives_a_range_and_no_note(ctest_t *test) {
    mix_sales_book *book = a_night();
    a_scheme(1, 2);
    const char *text = door(book, 3100);
    CHECK(test, strstr(text, "\"visitors_milli\":4000,\"visitors_most_milli\":5000,\"scheme\":\"set\",") != NULL);
}

static const mix_kit_line at_other[] = {{"2001", 3000, 1800, 0}, {"2003", 1000, 0, 0}};

static int64_t whole_milli(const char *from, const char **after) {
    int64_t value = 0;
    while (*from >= '0' && *from <= '9') value = value * 10 + (*from++ - '0');
    if (after != NULL) *after = from;
    return value * 1000;
}

static bool sheet_has(const char *sheet, const char *name, int64_t value) {
    char expected[WORD_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, expected, sizeof expected)) return false;
    core_buf_put_char(&buffer, '"');
    core_buf_put_str(&buffer, core_str_from_cstr(name));
    core_buf_put_str(&buffer, core_str_from_cstr("\":"));
    core_buf_put_u64(&buffer, (uint64_t)value);
    core_buf_put_char(&buffer, ',');
    return strstr(sheet, core_buf_cstr(&buffer)) != NULL;
}

static bool sheet_has_both(const char *sheet, const char *least, const char *most, const char *said) {
    const char *after = said;
    int64_t from = whole_milli(said, &after);
    int64_t until = strncmp(after, " to ", 4) == 0 ? whole_milli(after + 4, NULL) : from;
    return after != said && sheet_has(sheet, least, from) && sheet_has(sheet, most, until);
}

static bool the_tool_gives(const char *sheet) {
    const char *text = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text;
    const char *visitors = strstr(text, "night of 2026-01-09: ");
    const char *free = visitors == NULL ? NULL : strstr(visitors, "paid, ");
    if (free == NULL) return false;
    return sheet_has_both(sheet, "visitors_milli", "visitors_most_milli", visitors + strlen("night of 2026-01-09: ")) &&
           sheet_has_both(sheet, "free_milli", "free_most_milli", free + strlen("paid, "));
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
    CHECK(test, strstr(text, "\"not_tickets_cents\":400,") != NULL &&
                strstr(text, "\"at_bar_cents\":4000,\"at_bar_milli\":4000,\"at_till_cents\":1800,\"at_till_milli\":3000,") != NULL);
}

static void t_tickets_sold_only_at_the_bar_still_count(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    const char *text = door_with_the_tools_scheme(book);
    CHECK(test, the_tool_gives(text));
    CHECK(test, strstr(text, "\"sold\":\"known\",\"door_cents\":3100,\"has_lines\":false,\"receipts_cents\":0,") != NULL &&
                strstr(text, "\"tickets\":[]}") != NULL);
}

static void t_receipts_without_lines_are_said_over_every_till(ctest_t *test) {
    mix_sales_book *book = a_night();
    CHECK(test, strstr(door(book, 3100), "\"no_lines_count\":0,") != NULL);
    kit_money_at(50, 900, 1);
    CHECK(test, strstr(door(book, 3100), "\"no_lines_count\":1,") != NULL);
    sell((attend_receipt){.receipt = 5, .reg = MIX_REG_BAR, .lines = at_bar, .count = 1});
    row_of(book, 5)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 3100), "\"no_lines_count\":2,") != NULL);
    for (uint32_t receipt = 1; receipt <= 4; receipt++) row_of(book, receipt)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 3100), "\"sold\":\"unknown\",") != NULL && strstr(door(book, 3100), "\"no_lines_count\":null,") != NULL);
}

static void t_no_free_entry_is_said_only_where_it_is_known(ctest_t *test) {
    static const mix_kit_line one[] = {{"2001", 1000, 600, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    sell((attend_receipt){.receipt = 9, .lines = one, .count = 1});
    CHECK(test, strstr(door(book, 600), "\"free_milli\":0,\"free_most_milli\":0,") != NULL);
    kit_money_at(50, 900, 1);
    CHECK(test, strstr(door(book, 1500), "\"free_milli\":null,\"free_most_milli\":null,") != NULL &&
                strstr(door(book, 1500), "\"visitors_milli\":1000,") != NULL);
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
    CHECK(test, strstr(text, "\"scheme\":\"two_series\",") != NULL && the_tool_gives(text));
}

static void t_an_unnamed_product_shows_its_inventory_number(ctest_t *test) {
    static const mix_kit_line unnamed[] = {{"2009", 1000, 500, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    kit_item("2009", 709, ENTRY_GROUP);
    sell((attend_receipt){.receipt = 9, .lines = unnamed, .count = 1});
    CHECK(test, strstr(door(book, 500), "\"tickets\":[{\"inventory\":\"2009\",\"unit_cents\":500,\"sold_milli\":1000,\"cents\":500,\"name\":null}]") != NULL);
}

static void t_past_the_kept_prices_the_rest_is_other_tickets(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    int64_t total = 0;
    int64_t listed = 0;
    memset(&schemes, 0, sizeof schemes);
    for (uint32_t index = 0; index < MANY_PRICES; index++) {
        mix_kit_line line = {"2001", 1000, (int32_t)(100 + index), 0};
        total += line.line_cents;
        if (index >= MIX_ATTEND_SHEET_PRICES - MIX_ATTEND_SHEET_TICKETS && index < MIX_ATTEND_SHEET_PRICES) listed += line.line_cents;
        sell((attend_receipt){.receipt = 100 + index, .lines = &line, .count = 1});
    }
    const char *text = door(book, total);
    CHECK(test, sheet_has(text, "other_tickets_cents", total - listed) && sheet_has(text, "receipts_cents", total));
    CHECK(test, sheet_has(text, "other_tickets_milli", INT64_C(1000) * (MANY_PRICES - MIX_ATTEND_SHEET_TICKETS)));
    CHECK(test, strstr(text, "\"tickets\":[{\"name\":\"Entry early\",\"unit_cents\":355,") != NULL);
}

static void t_discounts_surcharges_refunds_and_lost_lines_are_gaps(ctest_t *test) {
    mix_sales_book *book = a_night();
    row_of(book, 1)->total_cents = 800;
    row_of(book, 2)->total_cents = 1600;
    CHECK(test, strstr(door(book, 2500), "\"door_cents\":2500,") != NULL &&
                strstr(door(book, 2500), "\"receipts_cents\":2400,\"not_tickets_cents\":400,\"discount_cents\":800,\"above_cents\":100,") != NULL);
    row_of(book, 2)->kind = MIX_KIND_REFUND;
    row_of(book, 2)->total_cents = 1400;
    CHECK(test, strstr(door(book, 2200), "\"receipts_cents\":2200,\"not_tickets_cents\":400,\"discount_cents\":800,\"above_cents\":-100,") != NULL);
    row_of(book, 1)->line_first = book->lines_written;
    CHECK(test, strstr(door(book, 2200), "\"receipts_cents\":1400,\"not_tickets_cents\":0,\"discount_cents\":0,\"above_cents\":-100,") != NULL);
}

static void t_a_night_with_no_lines_says_that_and_nothing_else(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    CHECK(test, strstr(door(book, 0), "\"final\":true,\"sold\":\"unknown\",\"door_cents\":0,\"has_lines\":null,\"receipts_cents\":null,") != NULL &&
                strstr(door(book, 0), "\"visitors_milli\":null,") != NULL && strstr(door(book, 0), "\"tickets\":[]}") != NULL);
    kit_money_at(5, 900, 1);
    CHECK(test, strstr(door(book, 900), "\"sold\":\"unknown\",\"door_cents\":900,") != NULL);
    CHECK(test, strstr(door(book, 0), "\"sold\":\"unknown\",\"door_cents\":0,") != NULL);
}

static void t_a_night_without_a_door_says_that_none_were_sold(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    memset(&schemes, 0, sizeof schemes);
    memset(&free_book, 0, sizeof free_book);
    static const mix_kit_line drink[] = {{"1001", 1000, 400, 0}};
    sell((attend_receipt){.receipt = 7, .reg = MIX_REG_BAR, .lines = drink, .count = 1});
    CHECK(test, strstr(door(book, 0), "\"sold\":\"known\",\"door_cents\":0,\"has_lines\":false,\"receipts_cents\":0,") != NULL &&
                strstr(door(book, 0), "\"visitors_milli\":null,") != NULL && strstr(door(book, 0), "\"tickets\":[]}") != NULL);
    CHECK(test, strstr(door(book, 500), "\"sold\":\"unknown\",\"door_cents\":500,") != NULL);
}

static void t_an_open_night_is_not_final_and_no_record_is_unknown(ctest_t *test) {
    uint32_t bytes = 0;
    mix_sales_book *book = a_night();
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                                 .scratch = &sheet_scratch, .door_cents = 3100, .night = NIGHT, .open = true};
    CHECK(test, mix_attend_door_collect(&read, place, sizeof place, &bytes));
    CHECK(test, strstr(sheet(bytes), "\"final\":false,\"sold\":\"known\",") != NULL);
    read.money_unknown = true;
    CHECK(test, mix_attend_door_collect(&read, place, sizeof place, &bytes));
    CHECK(test, strstr(sheet(bytes), "\"sold\":\"unknown\",") != NULL && strstr(sheet(bytes), "\"tickets\":[]}") != NULL);
}

static void t_more_than_forty_prices_end_in_other_tickets(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&schemes, 0, sizeof schemes);
    for (uint32_t index = 0; index < PRICES; index++) {
        mix_kit_line line = {"2001", 1000, (int32_t)(5000 - index * 100), 0};
        sell((attend_receipt){.receipt = 100 + index, .lines = &line, .count = 1});
    }
    const char *text = door(book, 123000);
    CHECK(test, strstr(text, "\"other_tickets_cents\":1000,\"other_tickets_milli\":1000,") != NULL &&
                strstr(text, "\"tickets\":[{\"name\":\"Entry early\",\"unit_cents\":5000,") != NULL);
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
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                                 .scratch = &sheet_scratch, .night = NIGHT};
    CHECK(test, !mix_attend_door_collect(&read, place, 8, &bytes) && bytes == 0u);
    CHECK(test, collect(book, 10957, 0, &bytes) && collect(book, 47481, 0, &bytes));
    CHECK_EQ_STR(test, door(book, INT64_MIN), "not written");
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
    (void)snprintf(before, sizeof before, "%s: %lld for ", name, (long long)(sold_milli / 1000));
    return sold_milli % 1000 == 0 && tells(text, before, cents, " EUR");
}

static mix_sales_book *a_door_night_of(uint32_t *seed, int64_t *bar_cents) {
    mix_sales_book *book = attend_menu(entry_word);
    memset(&entries, 0, sizeof entries);
    memset(&schemes, 0, sizeof schemes);
    memset(&free_book, 0, sizeof free_book);
    *bar_cents = 0;
    for (uint32_t receipt = 0; receipt < SAME_RECEIPTS; receipt++) {
        const int32_t early = 1 + (int32_t)drawn(seed, 4);
        const int32_t late = (int32_t)drawn(seed, 3);
        const mix_kit_line lines[] = {{"2001", early * 1000, early * 800, 0}, {"2002", late * 1000, late * 1250, 0},
                                      {"2003", 1000, 0, 0}};
        const mix_kit_line drink = {"1001", 1000, (int32_t)(300 + drawn(seed, 200)), 0};
        sell((attend_receipt){.receipt = 1 + receipt, .lines = lines, .count = late > 0 ? 2 + (uint8_t)drawn(seed, 1) : 1});
        sell((attend_receipt){.receipt = 101 + receipt, .reg = MIX_REG_BAR, .lines = &drink, .count = 1});
        *bar_cents += drink.line_cents;
    }
    return book;
}

static void the_ticket_is_told(ctest_t *test, const char *facts, const char *text, const char *name) {
    char wanted[96];
    (void)snprintf(wanted, sizeof wanted, "{\"name\":\"%s\",\"unit_cents\":", name);
    const char *row = strstr(facts, wanted);
    CHECK_EQ_U64(test, row == NULL, strstr(text, name) == NULL);
    if (row == NULL) return;
    const int64_t unit = fact(row, "\"unit_cents\":");
    (void)snprintf(wanted, sizeof wanted, "%s at %lld.%02lld EUR", name, (long long)(unit / 100), (long long)(unit % 100));
    CHECK(test, tells_sold(text, wanted, fact(row, "\"sold_milli\":"), fact(row, "\"cents\":")));
}

static bool tells_visitors(const char *text, const char *facts) {
    char wanted[96];
    (void)snprintf(wanted, sizeof wanted, "2026-01-09: %lld visitors (", (long long)(fact(facts, "\"visitors_milli\":") / 1000));
    return strstr(text, wanted) != NULL;
}

static const char *attendance_of(const mix_sales_book *book, const mix_free_set *hand_free, const char *reason) {
    if (!attend_reset(book)) return "";
    if (hand_free != NULL && !attend_fold_free(hand_free, reason, 10)) return "";
    free_book = *attend_free();
    return attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text;
}

static void t_the_facts_and_the_tool_tell_the_same_amounts(ctest_t *test) {
    uint32_t seed = 29;
    for (uint32_t night = 0; night < SAME_NIGHTS; night++) {
        int64_t bar_cents = 0;
        mix_free_set hand = {.night = NIGHT, .people = testfit_u16(night % 5u), .reason_bytes = 0};
        const mix_sales_book *book = a_door_night_of(&seed, &bar_cents);
        const char *text = attendance_of(book, hand.people > 0u ? &hand : NULL, NULL);
        const char *facts = door(book, 0);
        CHECK(test, tells_visitors(text, facts));
        CHECK(test, tells(text, "Sales: income ", fact(facts, "\"receipts_cents\":") + bar_cents, " EUR, bar "));
        the_ticket_is_told(test, facts, text, "Entry early");
        the_ticket_is_told(test, facts, text, "Entry late");
    }
}

static bool has_no(const char *facts, const char *name) {
    const char *found = strstr(facts, name);
    return found == NULL || strncmp(found + strlen(name), "null", 4) == 0;
}

static void t_hand_free_matches_the_tool(ctest_t *test) {
    const mix_free_set with_reason = {.night = NIGHT, .people = 12, .reason_bytes = 11};
    mix_sales_book *book = a_night();
    const char *text = attendance_of(book, &with_reason, "band guests");
    const char *facts = door(book, 3100);
    CHECK(test, tells_visitors(text, facts) && strstr(facts, "\"hand_free\":12,\"hand_free_reason\":\"band guests\",") != NULL);
    CHECK(test, strstr(facts, "\"free_milli\":1000,\"free_most_milli\":1000,\"visitors_milli\":16000,") != NULL);
}

static void t_a_night_with_only_hand_free_says_at_least(ctest_t *test) {
    const mix_free_set twelve = {.night = NIGHT, .people = 12};
    mix_sales_book *book = attend_menu(entry_word);
    const char *text = attendance_of(book, &twelve, NULL);
    const char *facts = door(book, 0);
    uint32_t bytes = 0;
    CHECK(test, tells_visitors(text, facts));
    CHECK(test, strstr(facts, "\"sold\":\"unknown\",\"door_cents\":0,") != NULL);
    CHECK(test, has_no(facts, "\"visitors_most_milli\":") && strstr(facts, "\"visitors_milli\":12000,") != NULL);
    CHECK(test, has_no(facts, "\"free_milli\":"));
    mix_attend_door_read read = {.book = book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                                 .scratch = &sheet_scratch, .night = NIGHT, .money_unknown = true};
    CHECK(test, mix_attend_door_collect(&read, place, sizeof place, &bytes));
    CHECK(test, has_no(sheet(bytes), "\"visitors_most_milli\":") && strstr(sheet(bytes), "\"visitors_milli\":12000,") != NULL);
}

static void t_hand_free_counts_at_both_ends_of_a_range(ctest_t *test) {
    mix_sales_book *book = a_night();
    const char *facts = door_with_the_tools_scheme(book);
    int64_t least = fact(facts, "\"visitors_milli\":");
    int64_t most = fact(facts, "\"visitors_most_milli\":");
    CHECK(test, least > 0 && most > least);
    free_book.nights[0] = (mix_free_night){.night = NIGHT, .people = 12};
    free_book.count = 1;
    facts = door(book, 3100);
    CHECK_EQ_I64(test, fact(facts, "\"visitors_milli\":"), least + 12000);
    CHECK_EQ_I64(test, fact(facts, "\"visitors_most_milli\":"), most + 12000);
}

CTEST_SUITE("mix_attend_door", {"hand_free_counts_at_both_ends_of_a_range", t_hand_free_counts_at_both_ends_of_a_range},
            {"the_facts_and_the_tool_tell_the_same_amounts", t_the_facts_and_the_tool_tell_the_same_amounts},
            {"hand_free_matches_the_tool", t_hand_free_matches_the_tool},
            {"a_night_with_only_hand_free_says_at_least", t_a_night_with_only_hand_free_says_at_least},
            {"the_table_holds_facts_and_all_but_the_night_is_money", t_the_table_holds_facts_and_all_but_the_night_is_money},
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
            {"an_open_night_is_not_final", t_an_open_night_is_not_final_and_no_record_is_unknown},
            {"more_than_forty_prices_end_in_other_tickets", t_more_than_forty_prices_end_in_other_tickets},
            {"equal_money_keeps_the_menu_order", t_equal_money_keeps_the_menu_order},
            {"bad_asks_are_refused", t_bad_asks_are_refused})
