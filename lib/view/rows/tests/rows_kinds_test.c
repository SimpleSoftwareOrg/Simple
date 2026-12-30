#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { KINDS_TAIL_BYTES = 512, KINDS_TEXT_BYTES = 1024, KINDS_WORDS_BYTES = 128, KINDS_COLUMNS = 7 };
enum { KEY_NUMBER = 1, KEY_MONEY, KEY_DAY, KEY_MOMENT, KEY_CLOCK, KEY_STATE, KEY_LINK };

static const rows_field kinds_columns[KINDS_COLUMNS] = {
    {.name = "count", .shape = 1, .key = KEY_NUMBER, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Count"},
    {.name = "sum", .shape = 1, .key = KEY_MONEY, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 4, .label = "Sum"},
    {.name = "day", .shape = 1, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = 1, .label = "Day"},
    {.name = "moment", .shape = 1, .key = KEY_MOMENT, .kind = ROWS_COLUMN_MOMENT, .rank = 2, .class = 1, .label = "Written"},
    {.name = "clock", .shape = 1, .key = KEY_CLOCK, .kind = ROWS_COLUMN_CLOCK, .rank = 1, .class = 1, .label = "From"},
    {.name = "state", .shape = 1, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "State"},
    {.name = "thing", .shape = 1, .key = KEY_LINK, .kind = ROWS_COLUMN_LINK, .rank = 3, .class = 1, .label = "Thing"},
};
static const rows_table kinds_table = {.columns = kinds_columns, .shape = 1, .column_count = KINDS_COLUMNS};

static unsigned char kinds_tail[KINDS_TAIL_BYTES];
static char kinds_text[KINDS_TEXT_BYTES];
static char kinds_words[KINDS_WORDS_BYTES];
static core_buf_t kinds_buffer;
static uint8_t kinds_told_kind;
static int64_t kinds_told_value;
static const char *kinds_told_words;

static core_str_t kinds_plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static core_str_t kinds_told(void *context, uint8_t kind, int64_t value) {
    (void)context;
    kinds_told_kind = kind;
    kinds_told_value = value;
    return core_str_from_cstr(kinds_told_words);
}

static rows kinds_begin(void) {
    rows builder = {.bytes = kinds_tail, .capacity = KINDS_TAIL_BYTES, .data = true};
    rows_begin(&builder, 1);
    return builder;
}

static const char *kinds_json_with(const rows *builder, rows_told_fn told) {
    rows_words words = {.place = kinds_words, .capacity = sizeof kinds_words, .shown = kinds_plain,
                        .broken = core_str_from_cstr("(broken)"), .told = told};
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    if (builder->overflow || !rows_data_open(&data, kinds_tail, builder->used, &kinds_table)) return "not opened";
    if (!core_buf_init(&kinds_buffer, kinds_text, sizeof kinds_text) || !json_w_init(&writer, &kinds_buffer)) return "no writer";
    if (!rows_data_next(&data, &place) || !rows_data_write(&data, place, &words, &writer)) return "not written";
    return json_w_done(&writer) ? core_buf_cstr(&kinds_buffer) : "not done";
}

static const char *kinds_json(const rows *builder) {
    return kinds_json_with(builder, NULL);
}

static void t_each_kind_there_and_back(ctest_t *test) {
    rows builder = kinds_begin();
    rows_signed_data(&builder, KEY_NUMBER, -3);
    rows_cents_data(&builder, KEY_MONEY, -431050);
    rows_unsigned_data(&builder, KEY_DAY, 20812);
    rows_signed_data(&builder, KEY_MOMENT, 1798243200);
    rows_unsigned_data(&builder, KEY_CLOCK, 1320);
    rows_text_data(&builder, KEY_STATE, core_str_from_cstr("late"));
    rows_text_data(&builder, KEY_LINK, core_str_from_cstr("night:20812"));
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"count\":-3,\"sum\":-431050,\"day\":20812,\"moment\":1798243200,\"clock\":1320,"
                                             "\"state\":\"late\",\"thing\":\"night:20812\"}");
    CHECK_EQ_U64(test, builder.shown, 0);
}

static void t_the_cells_of_a_reply_fit_the_new_kinds_too(ctest_t *test) {
    rows builder = kinds_begin();
    rows_signed(&builder, KEY_NUMBER, 12);
    rows_cents(&builder, KEY_MONEY, 5);
    rows_text(&builder, KEY_STATE, core_str_from_cstr("open"));
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"count\":12,\"sum\":5,\"state\":\"open\"}");
}

static void t_signed_and_money_cells_have_their_own_bytes(ctest_t *test) {
    static const unsigned char expected[] = {1, 1, 0, 11, 7, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                             12, 8, 0x9C, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    rows builder = kinds_begin();
    rows_signed_data(&builder, 7, -2);
    rows_cents_data(&builder, 8, -100);
    CHECK_EQ_U64(test, builder.used, sizeof expected);
    CHECK(test, memcmp(kinds_tail, expected, sizeof expected) == 0);
}

static void t_a_text_reply_never_holds_them(ctest_t *test) {
    char place[KINDS_WORDS_BYTES];
    core_buf_t text;
    rows builder = {.bytes = kinds_tail, .capacity = KINDS_TAIL_BYTES};
    rows_begin(&builder, 1);
    rows_signed_data(&builder, KEY_NUMBER, -3);
    rows_cents_data(&builder, KEY_MONEY, -431050);
    CHECK_EQ_U64(test, builder.used, 3);
    CHECK(test, core_buf_init(&text, place, sizeof place));
    builder = kinds_begin();
    rows_signed_data(&builder, KEY_NUMBER, -3);
    CHECK_EQ_U64(test, rows_render(kinds_tail, builder.used, &text), ROWS_MALFORMED);
    builder = kinds_begin();
    rows_cents_data(&builder, KEY_MONEY, 3);
    CHECK_EQ_U64(test, rows_render(kinds_tail, builder.used, &text), ROWS_MALFORMED);
}

static void t_money_is_a_cell_of_cents_and_nothing_else_is(ctest_t *test) {
    static const uint8_t numbers[] = {KEY_NUMBER, KEY_DAY, KEY_MOMENT, KEY_CLOCK};
    rows builder = kinds_begin();
    rows_signed_data(&builder, KEY_MONEY, 4310);
    CHECK_EQ_STR(test, kinds_json(&builder), "not written");
    for (size_t index = 0; index < sizeof numbers; index++) {
        builder = kinds_begin();
        rows_cents_data(&builder, numbers[index], 4310);
        CHECK_EQ_STR(test, kinds_json(&builder), "not written");
    }
}

static void t_text_in_a_number_and_a_number_in_a_text_kind_fail_the_write(ctest_t *test) {
    for (uint8_t key = KEY_NUMBER; key <= KEY_CLOCK; key++) {
        rows builder = kinds_begin();
        rows_text_data(&builder, key, core_str_from_cstr("12"));
        CHECK_EQ_STR(test, kinds_json(&builder), "not written");
    }
    for (uint8_t key = KEY_STATE; key <= KEY_LINK; key++) {
        rows builder = kinds_begin();
        rows_unsigned_data(&builder, key, 12);
        CHECK_EQ_STR(test, kinds_json(&builder), "not written");
    }
}

static void t_a_number_a_browser_would_round_is_the_mark(ctest_t *test) {
    rows builder = kinds_begin();
    rows_signed_data(&builder, KEY_NUMBER, -9007199254740991);
    rows_cents_data(&builder, KEY_MONEY, 9007199254740991);
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"count\":-9007199254740991,\"sum\":9007199254740991}");
    builder = kinds_begin();
    rows_signed_data(&builder, KEY_NUMBER, -9007199254740992);
    rows_cents_data(&builder, KEY_MONEY, 9007199254740992);
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"count\":\"(broken)\",\"sum\":\"(broken)\"}");
}

static void t_a_clock_has_minutes_0_to_1439(ctest_t *test) {
    rows builder = kinds_begin();
    rows_unsigned_data(&builder, KEY_CLOCK, 1439);
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"clock\":1439}");
    builder = kinds_begin();
    rows_unsigned_data(&builder, KEY_CLOCK, 1440);
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"clock\":\"(broken)\"}");
    builder = kinds_begin();
    rows_signed_data(&builder, KEY_CLOCK, -1);
    CHECK_EQ_STR(test, kinds_json(&builder), "{\"clock\":\"(broken)\"}");
}

static const char *kinds_link(const char *link) {
    rows builder = kinds_begin();
    rows_text_data(&builder, KEY_LINK, core_str_from_cstr(link));
    return kinds_json(&builder);
}

static void t_a_link_is_a_thing_and_an_id(ctest_t *test) {
    static const char *const bad[] = {"", "night", ":4", "night:", "Night:4", "night:4 5", "https://a.example/",
                                      "night:12345678901234567890123456789012345678901234567890123456789012345"};
    CHECK_EQ_STR(test, kinds_link("stock_line:12:3"), "{\"thing\":\"stock_line:12:3\"}");
    CHECK_EQ_STR(test, kinds_link("night:1234567890123456789012345678901234567890123456789012345678901234"),
                 "{\"thing\":\"night:1234567890123456789012345678901234567890123456789012345678901234\"}");
    for (size_t index = 0; index < 8; index++) CHECK_EQ_STR(test, kinds_link(bad[index]), "{\"thing\":\"(broken)\"}");
}

static void t_the_callers_words_stand_for_a_number(ctest_t *test) {
    rows builder = kinds_begin();
    rows_cents_data(&builder, KEY_MONEY, -431050);
    kinds_told_words = "minus a lot";
    CHECK_EQ_STR(test, kinds_json_with(&builder, kinds_told), "{\"sum\":\"minus a lot\"}");
    CHECK_EQ_U64(test, kinds_told_kind, 6);
    CHECK(test, kinds_told_value == -431050);
    kinds_told_words = "";
    CHECK_EQ_STR(test, kinds_json_with(&builder, kinds_told), "{\"sum\":\"(broken)\"}");
    kinds_told_words = "half \xC3";
    CHECK_EQ_STR(test, kinds_json_with(&builder, kinds_told), "{\"sum\":\"(broken)\"}");
}

static core_str_t kinds_led(void *context, core_str_t link) {
    (void)context;
    if (core_str_eq(link, core_str_from_cstr("night:20812"))) return core_str_from_cstr("/night/20812");
    return core_str_eq(link, core_str_from_cstr("night:2")) ? core_str_from_cstr("/\xff") : (core_str_t){0};
}

static const char *kinds_way(const char *link) {
    rows builder = kinds_begin();
    rows_words words = {.place = kinds_words, .capacity = sizeof kinds_words, .shown = kinds_plain,
                        .broken = core_str_from_cstr("(broken)"), .led = kinds_led};
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    rows_text_data(&builder, KEY_LINK, core_str_from_cstr(link));
    if (!rows_data_open(&data, kinds_tail, builder.used, &kinds_table) || !rows_data_next(&data, &place)) return "not opened";
    if (!core_buf_init(&kinds_buffer, kinds_text, sizeof kinds_text) || !json_w_init(&writer, &kinds_buffer)) return "no writer";
    return rows_data_write(&data, place, &words, &writer) ? core_buf_cstr(&kinds_buffer) : "not written";
}

static void t_a_link_becomes_what_the_caller_says(ctest_t *test) {
    CHECK_EQ_STR(test, kinds_way("night:20812"), "{\"thing\":\"/night/20812\"}");
    CHECK_EQ_STR(test, kinds_way("night:1"), "{\"thing\":\"(broken)\"}");
    CHECK_EQ_STR(test, kinds_way("night:2"), "{\"thing\":\"(broken)\"}");
    CHECK_EQ_STR(test, kinds_way("/night/20812"), "{\"thing\":\"(broken)\"}");
}

static void t_only_a_link_leads_to_a_thing(ctest_t *test) {
    rows_field column = kinds_columns[KINDS_COLUMNS - 1];
    const rows_table table = {.columns = &column, .shape = 1, .column_count = 1};
    column.thing = "night";
    CHECK(test, rows_table_sound(&table));
    column.thing = "Night";
    CHECK(test, !rows_table_sound(&table));
    column.thing = "night";
    column.kind = ROWS_COLUMN_STATE;
    CHECK(test, !rows_table_sound(&table));
}

CTEST_SUITE("rows_kinds", {"each_kind_there_and_back", t_each_kind_there_and_back},
            {"the_cells_of_a_reply_fit_the_new_kinds_too", t_the_cells_of_a_reply_fit_the_new_kinds_too},
            {"signed_and_money_cells_have_their_own_bytes", t_signed_and_money_cells_have_their_own_bytes},
            {"a_text_reply_never_holds_them", t_a_text_reply_never_holds_them},
            {"money_is_a_cell_of_cents_and_nothing_else_is", t_money_is_a_cell_of_cents_and_nothing_else_is},
            {"text_in_a_number_and_a_number_in_a_text_kind_fail_the_write",
             t_text_in_a_number_and_a_number_in_a_text_kind_fail_the_write},
            {"a_number_a_browser_would_round_is_the_mark", t_a_number_a_browser_would_round_is_the_mark},
            {"a_clock_has_minutes_0_to_1439", t_a_clock_has_minutes_0_to_1439},
            {"a_link_is_a_thing_and_an_id", t_a_link_is_a_thing_and_an_id},
            {"the_callers_words_stand_for_a_number", t_the_callers_words_stand_for_a_number},
            {"a_link_becomes_what_the_caller_says", t_a_link_becomes_what_the_caller_says},
            {"only_a_link_leads_to_a_thing", t_only_a_link_leads_to_a_thing})
