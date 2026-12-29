#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { DATA_NIGHT = 1, DATA_POST = 2, DATA_READY = 3, DATA_WAIT = 4, DATA_SWITCH = 5, DATA_MORE = 9 };
enum { DATA_TAIL_BYTES = 2048, DATA_TEXT_BYTES = 4096, DATA_WORDS_BYTES = 256 };

static const rows_field data_columns[] = {
    {.name = "event", .shape = DATA_NIGHT, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = DATA_NIGHT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "picture", .shape = DATA_NIGHT, .key = 3, .kind = ROWS_COLUMN_PICTURE},
    {.name = "price", .shape = DATA_NIGHT, .key = 4, .kind = ROWS_COLUMN_WORDS},
    {.name = "channel_name", .shape = DATA_POST, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = DATA_READY, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = DATA_WAIT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "enabled", .shape = DATA_SWITCH, .key = 1, .kind = ROWS_COLUMN_SWITCH},
};
static const rows_list data_lists[] = {
    {.name = "posts", .shape = DATA_POST, .parent = DATA_NIGHT},
    {.name = "ready", .shape = DATA_READY, .parent = DATA_POST},
    {.name = "wait", .shape = DATA_WAIT, .parent = DATA_POST},
    {.name = "switch", .shape = DATA_SWITCH, .parent = DATA_NIGHT},
};
static const rows_table data_table = {
    .columns = data_columns, .lists = data_lists, .shape = DATA_NIGHT, .column_count = 8, .list_count = 4};

static unsigned char data_tail[DATA_TAIL_BYTES];
static char data_text[DATA_TEXT_BYTES];
static char data_words[DATA_WORDS_BYTES];
static core_buf_t data_buffer;

static core_str_t data_plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static rows data_builder(void) {
    return (rows){.bytes = data_tail, .capacity = DATA_TAIL_BYTES, .data = true};
}

static bool data_open(rows_data *data, const rows *builder) {
    return !builder->overflow && rows_data_open(data, data_tail, builder->used, &data_table);
}

static const char *data_json_with(const rows *builder, rows_words_fn shown) {
    rows_words words = {.place = data_words, .capacity = sizeof data_words, .shown = shown, .broken = core_str_from_cstr("(broken)")};
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    if (!data_open(&data, builder)) return "not opened";
    if (!core_buf_init(&data_buffer, data_text, sizeof data_text) || !json_w_init(&writer, &data_buffer)) return "no writer";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) {
        if (!rows_data_write(&data, place, &words, &writer)) return "not written";
    }
    json_w_end_array(&writer);
    return json_w_done(&writer) ? core_buf_cstr(&data_buffer) : "not done";
}

static const char *data_json(const rows *builder) {
    return data_json_with(builder, data_plain);
}

static void data_night(rows *builder, uint64_t event, const char *title) {
    rows_begin(builder, DATA_NIGHT);
    rows_unsigned_data(builder, 1, event);
    rows_text(builder, 2, core_str_from_cstr(title));
}

static void data_named(rows *builder, uint16_t shape, const char *text) {
    rows_begin(builder, shape);
    rows_text(builder, 1, core_str_from_cstr(text));
}

static void t_rows_become_objects_with_every_list_also_an_empty_one(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "Lantern Night");
    data_named(&builder, DATA_POST, "Telegram");
    data_named(&builder, DATA_WAIT, "Waits for an OK");
    data_named(&builder, DATA_POST, "Google");
    data_night(&builder, 5, "Vinyl Sunday");
    CHECK_EQ_STR(test, data_json(&builder),
                 "[{\"event\":4,\"title\":\"Lantern Night\",\"posts\":[{\"channel_name\":\"Telegram\",\"ready\":[],\"wait\":"
                 "[{\"text\":\"Waits for an OK\"}]},{\"channel_name\":\"Google\",\"ready\":[],\"wait\":[]}],\"switch\":[]},"
                 "{\"event\":5,\"title\":\"Vinyl Sunday\",\"posts\":[],\"switch\":[]}]");
}

static void t_layout_unknown_rows_and_unknown_keys_are_left_out(ctest_t *test) {
    rows builder = data_builder();
    rows_literal(&builder, "Nights:\n");
    data_night(&builder, 4, "Lantern Night");
    rows_literal(&builder, " and more\n");
    rows_text(&builder, 200, core_str_from_cstr("no name"));
    data_named(&builder, DATA_MORE, "2 more");
    data_named(&builder, DATA_POST, "Telegram");
    CHECK_EQ_STR(test, data_json(&builder), "[{\"event\":4,\"title\":\"Lantern Night\",\"posts\":[{\"channel_name\":\"Telegram\","
                                            "\"ready\":[],\"wait\":[]}],\"switch\":[]}]");
}

static void t_words_are_strings_as_the_reply_shows_them(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_text_masked(&builder, 2, (core_str_t){"a\nb\"c", 5}, ROWS_MASK_QUESTION);
    rows_cents(&builder, 4, -1250);
    rows_begin(&builder, DATA_NIGHT);
    rows_text_spaced(&builder, 2, (core_str_t){"a\tb", 3});
    rows_signed(&builder, 4, -7);
    CHECK_EQ_STR(test, data_json(&builder), "[{\"title\":\"a?b\\\"c\",\"price\":\"-12.50\",\"posts\":[],\"switch\":[]},"
                                            "{\"title\":\"a b\",\"price\":\"-7\",\"posts\":[],\"switch\":[]}]");
}

static void t_an_identity_is_a_number_up_to_what_a_browser_keeps_exact(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_unsigned(&builder, 1, 9007199254740991u);
    rows_begin(&builder, DATA_NIGHT);
    rows_unsigned(&builder, 1, 9007199254740992u);
    rows_begin(&builder, DATA_NIGHT);
    rows_signed(&builder, 1, -9007199254740991);
    rows_begin(&builder, DATA_NIGHT);
    rows_signed(&builder, 1, -9007199254740992);
    rows_begin(&builder, DATA_NIGHT);
    rows_text(&builder, 1, core_str_from_cstr("7c1e"));
    CHECK_EQ_STR(test, data_json(&builder),
                 "[{\"event\":9007199254740991,\"posts\":[],\"switch\":[]},{\"event\":\"9007199254740992\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":-9007199254740991,\"posts\":[],\"switch\":[]},{\"event\":\"-9007199254740992\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":\"7c1e\",\"posts\":[],\"switch\":[]}]");
}

static void t_a_switch_is_true_or_false_and_no_cells_give_an_empty_object(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "One");
    rows_begin(&builder, DATA_SWITCH);
    rows_unsigned_data(&builder, 1, 1);
    rows_begin(&builder, DATA_SWITCH);
    rows_unsigned_data(&builder, 1, 0);
    rows_begin(&builder, DATA_SWITCH);
    CHECK_EQ_STR(test, data_json(&builder),
                 "[{\"event\":4,\"title\":\"One\",\"posts\":[],\"switch\":[{\"enabled\":true},{\"enabled\":false},{}]}]");
}

static uint32_t data_kinds[ROWS_COLUMN_SWITCH + 1];

static core_str_t data_shout(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    data_kinds[kind]++;
    return kind == ROWS_COLUMN_WORDS ? core_str_from_cstr("words") : text;
}

static void t_every_text_goes_through_the_callers_function_with_its_kind(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_text(&builder, 1, core_str_from_cstr("id-1"));
    rows_text(&builder, 2, core_str_from_cstr("Lantern Night"));
    rows_text_data(&builder, 3, core_str_from_cstr("/screens/pictures/a.jpg"));
    rows_cents(&builder, 4, 5);
    CHECK_EQ_STR(test, data_json_with(&builder, data_shout),
                 "[{\"event\":\"id-1\",\"title\":\"words\",\"picture\":\"/screens/pictures/a.jpg\",\"price\":\"words\",\"posts\":[],"
                 "\"switch\":[]}]");
    CHECK_EQ_U64(test, data_kinds[ROWS_COLUMN_WORDS], 2);
    CHECK_EQ_U64(test, data_kinds[ROWS_COLUMN_IDENTITY], 1);
    CHECK_EQ_U64(test, data_kinds[ROWS_COLUMN_PICTURE], 1);
}

static core_str_t data_short(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return core_str_from_cstr(text.ptr[0] == 'a' ? "ab" : "/a.jpg");
}

static void t_an_identity_or_a_picture_that_cleaning_changes_is_the_mark(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_text(&builder, 1, core_str_from_cstr("ab"));
    rows_text(&builder, 3, core_str_from_cstr("/a.jpg"));
    rows_begin(&builder, DATA_NIGHT);
    rows_text(&builder, 1, core_str_from_cstr("a\xE2\x80\x8B" "b"));
    rows_text(&builder, 3, core_str_from_cstr("/b.jpg"));
    rows_begin(&builder, DATA_NIGHT);
    rows_unsigned_data(&builder, 1, UINT64_MAX);
    CHECK_EQ_STR(test, data_json_with(&builder, data_short),
                 "[{\"event\":\"ab\",\"picture\":\"/a.jpg\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":\"(broken)\",\"picture\":\"(broken)\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":\"(broken)\",\"posts\":[],\"switch\":[]}]");
}

static void t_of_two_cells_with_one_name_the_first_counts(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "first");
    rows_text(&builder, 2, core_str_from_cstr("second"));
    CHECK_EQ_STR(test, data_json(&builder), "[{\"event\":4,\"title\":\"first\",\"posts\":[],\"switch\":[]}]");
}

static void t_an_inner_row_without_its_outer_row_is_refused(ctest_t *test) {
    rows builder = data_builder();
    data_named(&builder, DATA_POST, "Telegram");
    CHECK_EQ_STR(test, data_json(&builder), "not opened");
    builder = data_builder();
    data_night(&builder, 4, "One");
    data_named(&builder, DATA_READY, "Goes out");
    CHECK_EQ_STR(test, data_json(&builder), "not opened");
    builder = data_builder();
    data_night(&builder, 4, "One");
    data_named(&builder, DATA_POST, "Telegram");
    data_night(&builder, 5, "Two");
    data_named(&builder, DATA_READY, "Goes out");
    CHECK_EQ_STR(test, data_json(&builder), "not opened");
}

static void t_an_inner_row_under_another_list_is_refused(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "One");
    rows_begin(&builder, DATA_SWITCH);
    data_named(&builder, DATA_READY, "Goes out");
    CHECK_EQ_STR(test, data_json(&builder), "not opened");
}

static void t_layout_and_inner_rows_never_stand_in_for_a_missing_cell(ctest_t *test) {
    char digits[ROWS_DIGITS_BYTES];
    rows builder = data_builder();
    rows_place place = {0};
    rows_data data;
    rows_begin(&builder, DATA_NIGHT);
    rows_literal(&builder, "- ");
    rows_begin(&builder, DATA_POST);
    rows_text(&builder, 2, core_str_from_cstr("key two of the inner row"));
    CHECK(test, data_open(&data, &builder) && rows_data_next(&data, &place));
    CHECK(test, rows_data_text(&data, place, core_str_from_cstr("title"), digits).ptr == NULL);
    CHECK_EQ_STR(test, data_json(&builder), "[{\"posts\":[{\"ready\":[],\"wait\":[]}],\"switch\":[]}]");
}

static void t_a_cell_is_read_by_its_name_as_text(ctest_t *test) {
    char digits[ROWS_DIGITS_BYTES];
    rows builder = data_builder();
    rows_place place = {0};
    rows_data data;
    data_night(&builder, 42, "Lantern Night");
    data_named(&builder, DATA_POST, "Telegram");
    CHECK(test, data_open(&data, &builder) && rows_data_next(&data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("event"), digits), core_str_from_cstr("42")));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("title"), digits), core_str_from_cstr("Lantern Night")));
    CHECK(test, rows_data_text(&data, place, core_str_from_cstr("price"), digits).ptr == NULL);
    CHECK(test, rows_data_text(&data, place, core_str_from_cstr("channel_name"), digits).ptr == NULL);
    CHECK(test, rows_data_text(&data, place, core_str_from_cstr("posts"), digits).ptr == NULL);
    CHECK_EQ_U64(test, place.end, builder.used);
    CHECK(test, !rows_data_next(&data, &place));
}

static void t_a_number_is_read_by_its_name_as_a_number(ctest_t *test) {
    static const char *const missing[] = {"title", "price", "channel_name", "posts", "nothing"};
    rows builder = data_builder();
    rows_place place = {0};
    rows_data data;
    int64_t value = 7;
    data_night(&builder, 42, "Lantern Night");
    CHECK(test, data_open(&data, &builder) && rows_data_next(&data, &place));
    CHECK(test, rows_data_number(&data, place, core_str_from_cstr("event"), &value) && value == 42);
    for (size_t index = 0; index < sizeof missing / sizeof *missing; index++) {
        CHECK(test, !rows_data_number(&data, place, core_str_from_cstr(missing[index]), &value) && value == 42);
    }
}

static void t_a_number_without_a_place_is_none(ctest_t *test) {
    rows builder = data_builder();
    rows_place place = {0};
    rows_data data;
    int64_t value = 7;
    data_night(&builder, 42, "Lantern Night");
    CHECK(test, data_open(&data, &builder) && rows_data_next(&data, &place));
    CHECK(test, !rows_data_number(&data, (rows_place){0}, core_str_from_cstr("event"), &value));
    CHECK(test, !rows_data_number(NULL, place, core_str_from_cstr("event"), &value));
    CHECK(test, !rows_data_number(&data, place, core_str_from_cstr("event"), NULL));
}

static void t_a_damaged_tail_or_table_is_never_opened(ctest_t *test) {
    static const rows_table unsound = {.columns = data_columns, .shape = DATA_NIGHT, .column_count = 8};
    rows builder = data_builder();
    rows_data data;
    data_night(&builder, 4, "Lantern Night");
    for (uint32_t bytes = 1; bytes < builder.used; bytes++) {
        bool whole = bytes == 3 || bytes == 13;
        CHECK_EQ_U64(test, rows_data_open(&data, data_tail, bytes, &data_table), whole);
    }
    CHECK(test, rows_data_open(&data, NULL, 0, &data_table));
    CHECK(test, !rows_data_open(&data, NULL, 3, &data_table));
    CHECK(test, !rows_data_open(&data, data_tail, builder.used, &unsound));
    CHECK(test, !rows_data_open(&data, data_tail, builder.used, NULL));
    CHECK(test, !rows_data_open(NULL, data_tail, builder.used, &data_table));
    CHECK(test, !rows_data_open(&data, data_tail + 3, builder.used - 3, &data_table));
}

static bool data_written(const rows *builder, size_t words_capacity, size_t text_capacity) {
    rows_words words = {.place = data_words, .capacity = words_capacity, .shown = data_plain, .broken = core_str_from_cstr("(broken)")};
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    if (!data_open(&data, builder) || !rows_data_next(&data, &place)) return false;
    if (!core_buf_init(&data_buffer, data_text, text_capacity) || !json_w_init(&writer, &data_buffer)) return false;
    return rows_data_write(&data, place, &words, &writer);
}

static void t_no_room_fails_the_whole_write(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_text_spaced(&builder, 2, core_str_from_cstr("a title"));
    CHECK(test, data_written(&builder, 7, sizeof data_text));
    CHECK(test, !data_written(&builder, 6, sizeof data_text));
    CHECK(test, !data_written(&builder, 7, 20));
}

static void t_a_mask_holds_in_every_kind_of_column(ctest_t *test) {
    rows builder = data_builder();
    rows_begin(&builder, DATA_NIGHT);
    rows_text_masked(&builder, 1, (core_str_t){"a\033\nb", 4}, ROWS_MASK_QUESTION);
    rows_text_spaced(&builder, 3, (core_str_t){"/a\tb", 4});
    rows_begin(&builder, DATA_NIGHT);
    rows_text_masked(&builder, 1, core_str_from_cstr("ab"), ROWS_MASK_QUESTION);
    rows_text_spaced(&builder, 3, core_str_from_cstr("/a"));
    rows_text_masked(&builder, 4, core_str_from_cstr("a\033b"), ROWS_MASK_QUESTION);
    CHECK_EQ_STR(test, data_json(&builder), "[{\"event\":\"(broken)\",\"picture\":\"(broken)\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":\"ab\",\"picture\":\"/a\",\"price\":\"a?b\",\"posts\":[],\"switch\":[]}]");
}

static void t_text_in_a_switch_fails_the_write(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "One");
    data_named(&builder, DATA_SWITCH, "true");
    CHECK_EQ_STR(test, data_json(&builder), "not written");
    builder = data_builder();
    data_night(&builder, 4, "One");
    rows_begin(&builder, DATA_SWITCH);
    rows_text_masked(&builder, 1, core_str_from_cstr("1"), ROWS_MASK_SPACE);
    CHECK_EQ_STR(test, data_json(&builder), "not written");
}

static core_str_t data_breaks(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    if (kind == ROWS_COLUMN_PICTURE) return (core_str_t){NULL, 4};
    return kind == ROWS_COLUMN_WORDS ? core_str_from_cstr("cut \xD0") : text;
}

static void t_one_broken_byte_marks_its_cell_and_keeps_the_row(ctest_t *test) {
    rows builder = data_builder();
    data_night(&builder, 4, "broken \xC3");
    rows_text(&builder, 3, core_str_from_cstr("/a.jpg"));
    rows_text(&builder, 4, core_str_from_cstr("5 at the door"));
    data_night(&builder, 5, "whole");
    rows_text(&builder, 3, core_str_from_cstr("/\xFF.jpg"));
    CHECK_EQ_STR(test, data_json(&builder),
                 "[{\"event\":4,\"title\":\"(broken)\",\"picture\":\"/a.jpg\",\"price\":\"5 at the door\",\"posts\":[],\"switch\":[]},"
                 "{\"event\":5,\"title\":\"whole\",\"picture\":\"(broken)\",\"posts\":[],\"switch\":[]}]");
    builder = data_builder();
    data_night(&builder, 4, "whole");
    rows_text(&builder, 3, core_str_from_cstr("/a.jpg"));
    CHECK_EQ_STR(test, data_json_with(&builder, data_breaks),
                 "[{\"event\":4,\"title\":\"(broken)\",\"picture\":\"(broken)\",\"posts\":[],\"switch\":[]}]");
    builder = data_builder();
    data_night(&builder, 4, "\xC3");
    CHECK_EQ_STR(test, data_json_with(&builder, data_shout), "[{\"event\":4,\"title\":\"(broken)\",\"posts\":[],\"switch\":[]}]");
}

static bool data_written_with(const rows_words *words) {
    rows builder = data_builder();
    json_writer_t writer;
    rows_place place = {0};
    rows_data data;
    data_night(&builder, 4, "One");
    if (!data_open(&data, &builder) || !rows_data_next(&data, &place)) return false;
    if (!core_buf_init(&data_buffer, data_text, sizeof data_text) || !json_w_init(&writer, &data_buffer)) return false;
    return rows_data_write(&data, place, words, &writer);
}

static void t_nothing_is_written_without_a_cleaner_a_place_and_a_mark(ctest_t *test) {
    const rows_words good = {.place = data_words, .capacity = 8, .shown = data_plain, .broken = core_str_from_cstr("(broken)")};
    rows_words words = good;
    CHECK(test, data_written_with(&good));
    CHECK(test, !data_written_with(NULL));
    words.shown = NULL;
    CHECK(test, !data_written_with(&words));
    CHECK_EQ_U64(test, core_buf_len(&data_buffer), 0);
    words = good;
    words.place = NULL;
    CHECK(test, !data_written_with(&words));
    words = good;
    words.broken = (core_str_t){NULL, 0};
    CHECK(test, !data_written_with(&words));
    words.broken = core_str_from_cstr("\xC3");
    CHECK(test, !data_written_with(&words));
}

CTEST_SUITE("rows_data",
            {"rows_become_objects_with_every_list_also_an_empty_one", t_rows_become_objects_with_every_list_also_an_empty_one},
            {"layout_unknown_rows_and_unknown_keys_are_left_out", t_layout_unknown_rows_and_unknown_keys_are_left_out},
            {"words_are_strings_as_the_reply_shows_them", t_words_are_strings_as_the_reply_shows_them},
            {"an_identity_is_a_number_up_to_what_a_browser_keeps_exact",
             t_an_identity_is_a_number_up_to_what_a_browser_keeps_exact},
            {"a_switch_is_true_or_false_and_no_cells_give_an_empty_object",
             t_a_switch_is_true_or_false_and_no_cells_give_an_empty_object},
            {"every_text_goes_through_the_callers_function_with_its_kind",
             t_every_text_goes_through_the_callers_function_with_its_kind},
            {"of_two_cells_with_one_name_the_first_counts", t_of_two_cells_with_one_name_the_first_counts},
            {"an_inner_row_without_its_outer_row_is_refused", t_an_inner_row_without_its_outer_row_is_refused},
            {"an_inner_row_under_another_list_is_refused", t_an_inner_row_under_another_list_is_refused},
            {"layout_and_inner_rows_never_stand_in_for_a_missing_cell",
             t_layout_and_inner_rows_never_stand_in_for_a_missing_cell},
            {"a_cell_is_read_by_its_name_as_text", t_a_cell_is_read_by_its_name_as_text},
            {"a_number_is_read_by_its_name_as_a_number", t_a_number_is_read_by_its_name_as_a_number},
            {"a_number_without_a_place_is_none", t_a_number_without_a_place_is_none},
            {"a_damaged_tail_or_table_is_never_opened", t_a_damaged_tail_or_table_is_never_opened},
            {"no_room_fails_the_whole_write", t_no_room_fails_the_whole_write},
            {"a_mask_holds_in_every_kind_of_column", t_a_mask_holds_in_every_kind_of_column},
            {"an_identity_or_a_picture_that_cleaning_changes_is_the_mark", t_an_identity_or_a_picture_that_cleaning_changes_is_the_mark},
            {"text_in_a_switch_fails_the_write", t_text_in_a_switch_fails_the_write},
            {"one_broken_byte_marks_its_cell_and_keeps_the_row", t_one_broken_byte_marks_its_cell_and_keeps_the_row},
            {"nothing_is_written_without_a_cleaner_a_place_and_a_mark", t_nothing_is_written_without_a_cleaner_a_place_and_a_mark})
