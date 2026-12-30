#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum {
    BOUND_COLUMNS = 60,
    BOUND_ROWS = 40,
    BOUND_STEP = 12,
    BOUND_NAME_BYTES = 8,
    BOUND_VALUE_BYTES = 24,
    BOUND_TAIL_BYTES = 65488,
    BOUND_JSON_BYTES = 131072
};

static char bound_names[ROWS_BOUND_COLUMNS + 1][BOUND_NAME_BYTES];
static rows_field bound_columns[ROWS_BOUND_COLUMNS + 1];
static unsigned char bound_tail[BOUND_TAIL_BYTES];
static char bound_json_place[2][BOUND_JSON_BYTES];
static char bound_words_place[BOUND_VALUE_BYTES];

static core_str_t bound_shown(void *context, uint8_t kind, core_str_t text) {
    return context == bound_words_place && kind != 0 ? text : core_str_from_cstr("");
}

static rows_words bound_words(void) {
    return (rows_words){.place = bound_words_place, .capacity = sizeof bound_words_place, .shown = bound_shown, .context = bound_words_place,
                        .broken = core_str_from_cstr("(broken)")};
}

static rows_table bound_table(uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        (void)snprintf(bound_names[index], BOUND_NAME_BYTES, "c%u", index);
        bound_columns[index] = (rows_field){.name = bound_names[index], .shape = 1, .key = (uint8_t)(index & UINT8_MAX), .kind = ROWS_COLUMN_WORDS,
                                            .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Words"};
    }
    return (rows_table){.columns = bound_columns, .shape = 1, .column_count = count};
}

static rows bound_begin(void) {
    memset(bound_tail, 0, sizeof bound_tail);
    return (rows){.bytes = bound_tail, .capacity = sizeof bound_tail, .data = true};
}

static void bound_fill_rows(rows *builder, uint32_t rows_wanted, uint16_t columns) {
    char value[BOUND_VALUE_BYTES];
    for (uint32_t row = 0; row < rows_wanted; row++) {
        rows_begin(builder, 1);
        for (uint16_t index = 0; index < columns; index++) {
            const char *word = index % BOUND_STEP == 0 ? "seen" : "hidden";
            (void)snprintf(value, sizeof value, "%s-%u-%u", word, (unsigned)row, (unsigned)index);
            rows_text_data(builder, (uint8_t)(index & UINT8_MAX), core_str_from_cstr(value));
        }
    }
}

static const char *bound_written(const rows *builder, const rows_table *table, const rows_bound *bound) {
    core_buf_t json;
    json_writer_t writer;
    rows_data data;
    rows_words words = bound_words();
    if (builder->overflow || !rows_data_open(&data, bound_tail, builder->used, table)) return "not open";
    if (!core_buf_init(&json, bound_json_place[0], BOUND_JSON_BYTES) || !json_w_init(&writer, &json)) return "no room";
    return rows_data_write_bound(&data, bound, &words, &writer) ? core_buf_cstr(&json) : "not written";
}

static const char *bound_whole(const rows *builder, const rows_table *table) {
    core_buf_t json;
    json_writer_t writer;
    rows_data data;
    rows_place place = {0};
    rows_words words = bound_words();
    if (!rows_data_open(&data, bound_tail, builder->used, table)) return "not open";
    if (!core_buf_init(&json, bound_json_place[1], BOUND_JSON_BYTES) || !json_w_init(&writer, &json)) return "no room";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) {
        if (!rows_data_write(&data, place, &words, &writer)) return "not written";
    }
    json_w_end_array(&writer);
    return core_buf_cstr(&json);
}

static uint32_t bound_count(const char *text, const char *part) {
    uint32_t found = 0;
    for (const char *place = strstr(text, part); place != NULL; place = strstr(place + 1, part)) found++;
    return found;
}

static const rows_bound bound_everything = {.columns = {UINT64_MAX, UINT64_MAX}, .rows = UINT64_MAX};

static void t_forty_rows_of_sixty_columns_give_only_the_five_that_are_bound(ctest_t *test) {
    rows_bound bound = {.rows = UINT64_MAX};
    rows_table table = bound_table(BOUND_COLUMNS);
    rows builder = bound_begin();
    for (uint32_t index = 0; index < BOUND_COLUMNS; index += BOUND_STEP) bound.columns[0] |= UINT64_C(1) << index;
    bound_fill_rows(&builder, BOUND_ROWS, BOUND_COLUMNS);
    const char *json = bound_written(&builder, &table, &bound);
    CHECK_EQ_U64(test, bound_count(json, "\"seen-"), 200);
    CHECK_EQ_U64(test, bound_count(json, "\"c"), 200);
    CHECK_EQ_U64(test, bound_count(json, "hidden"), 0);
    CHECK(test, strncmp(json, "[{\"c0\":\"seen-0-0\",\"c12\":\"seen-0-12\",\"c24\":\"seen-0-24\",", 54) == 0);
}

static void t_with_every_column_the_rows_are_the_ones_of_the_whole_answer(ctest_t *test) {
    rows_table table = bound_table(BOUND_COLUMNS);
    rows builder = bound_begin();
    bound_fill_rows(&builder, BOUND_ROWS, BOUND_COLUMNS);
    const char *json = bound_written(&builder, &table, &bound_everything);
    CHECK(test, strcmp(json, bound_whole(&builder, &table)) == 0);
    CHECK_EQ_U64(test, bound_count(json, "hidden"), 2200);
}

static void t_a_class_left_out_is_nowhere_and_is_told(ctest_t *test) {
    static const rows_field columns[] = {
        {.name = "who", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_STAFF, .label = "Who"},
        {.name = "pay", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_PAY, .label = "Pay"}};
    rows_table table = {.columns = columns, .shape = 1, .column_count = 2};
    rows_bound bound = {.columns = {3}, .rows = 1, .classes_left_out = UINT32_C(1) << ROWS_CLASS_PAY};
    rows builder = bound_begin();
    rows_begin(&builder, 1);
    rows_text_data(&builder, 1, core_str_from_cstr("Ash"));
    rows_text_data(&builder, 2, core_str_from_cstr("marked"));
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"who\":\"Ash\"}]");
    CHECK(test, rows_bound_misses(&table, &bound));
    bound.columns[0] = 1;
    CHECK(test, !rows_bound_misses(&table, &bound));
    bound = (rows_bound){.columns = {3}, .rows = 1};
    CHECK(test, !rows_bound_misses(&table, &bound));
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"who\":\"Ash\",\"pay\":\"marked\"}]");
    bound.classes_left_out = UINT32_C(1) << ROWS_CLASS_PAY;
    builder = bound_begin();
    rows_begin(&builder, 1);
    rows_text_data(&builder, 1, core_str_from_cstr("Ash"));
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"who\":\"Ash\"}]");
}

static void t_only_the_kept_rows_are_written_and_never_more_than_sixty_four(ctest_t *test) {
    rows_table table = bound_table(1);
    rows_bound bound = {.columns = {1}, .rows = 5};
    rows builder = bound_begin();
    bound_fill_rows(&builder, 65, 1);
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"c0\":\"seen-0-0\"},{\"c0\":\"seen-2-0\"}]");
    bound.rows = 0;
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[]");
    bound.rows = UINT64_C(1) << 63;
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"c0\":\"seen-63-0\"}]");
    bound.rows = UINT64_MAX;
    CHECK_EQ_U64(test, bound_count(bound_written(&builder, &table, &bound), "seen"), 64);
}

static void t_a_column_past_the_hundred_and_twenty_eighth_is_never_written(ctest_t *test) {
    rows_table table = bound_table(129);
    rows builder = bound_begin();
    bound_fill_rows(&builder, 1, 129);
    const char *json = bound_written(&builder, &table, &bound_everything);
    CHECK_EQ_U64(test, bound_count(json, "\"c"), 128);
    CHECK_EQ_U64(test, bound_count(json, "\"c127\""), 1);
    CHECK_EQ_U64(test, bound_count(json, "\"c128\""), 0);
}

static const char *bound_lists(uint64_t columns) {
    static const rows_field fields[] = {
        {.name = "night", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Night"},
        {.name = "shift", .shape = 2, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Shift"},
        {.name = "person", .shape = 3, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Person"},
        {.name = "note", .shape = 4, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Note"}};
    static const rows_list lists[] = {{.name = "shifts", .shape = 2, .parent = 1}, {.name = "people", .shape = 3, .parent = 2},
                                      {.name = "notes", .shape = 4, .parent = 1}};
    rows_table table = {.columns = fields, .lists = lists, .shape = 1, .column_count = 4, .list_count = 3};
    rows_bound bound = {.columns = {columns}, .rows = 1};
    rows builder = bound_begin();
    for (uint16_t shape = 1; shape <= 4; shape++) {
        rows_begin(&builder, shape);
        rows_text_data(&builder, 1, core_str_from_cstr("x"));
    }
    return bound_written(&builder, &table, &bound);
}

static void t_a_list_is_there_only_when_something_in_it_is_bound(ctest_t *test) {
    CHECK_EQ_STR(test, bound_lists(1), "[{\"night\":\"x\"}]");
    CHECK_EQ_STR(test, bound_lists(4), "[{\"shifts\":[{\"people\":[{\"person\":\"x\"}]}]}]");
    CHECK_EQ_STR(test, bound_lists(8), "[{\"notes\":[{\"note\":\"x\"}]}]");
    CHECK_EQ_STR(test, bound_lists(0), "[{}]");
}

static void t_a_bound_word_is_the_word_of_the_text(ctest_t *test) {
    static char said[BOUND_VALUE_BYTES];
    static const rows_field columns[] = {
        {.name = "title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Words"}};
    rows_table table = {.columns = columns, .shape = 1, .column_count = 1};
    rows_bound bound = {.columns = {1}, .rows = 1};
    core_buf_t text;
    rows builder = bound_begin();
    rows_begin(&builder, 1);
    rows_text(&builder, 1, core_str_from_cstr("Quiz night"));
    CHECK(test, core_buf_init(&text, said, sizeof said));
    CHECK_EQ_U64(test, rows_render(bound_tail, builder.used, &text), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "Quiz night");
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"title\":\"Quiz night\"}]");
}

static void t_without_data_or_room_nothing_is_said_to_be_written(ctest_t *test) {
    char small[BOUND_VALUE_BYTES];
    core_buf_t json;
    json_writer_t writer;
    rows_data data;
    rows_words words = bound_words();
    rows_table table = bound_table(1);
    rows builder = bound_begin();
    bound_fill_rows(&builder, 2, 1);
    CHECK(test, rows_data_open(&data, bound_tail, builder.used, &table));
    CHECK(test, core_buf_init(&json, small, sizeof small) && json_w_init(&writer, &json));
    CHECK(test, !rows_data_write_bound(NULL, &bound_everything, &words, &writer));
    CHECK(test, !rows_data_write_bound(&data, NULL, &words, &writer));
    CHECK(test, !rows_data_write_bound(&data, &bound_everything, &words, NULL));
    CHECK(test, !rows_data_write_bound(&data, &bound_everything, &words, &writer));
    CHECK(test, !rows_bound_misses(NULL, &bound_everything) && !rows_bound_misses(&table, NULL));
}

static void t_a_column_that_tells_no_class_is_left_out_and_told(ctest_t *test) {
    static const rows_field columns[] = {
        {.name = "who", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Words"},
        {.name = "untold", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS}};
    rows_table table = {.columns = columns, .shape = 1, .column_count = 2};
    rows_bound bound = {.columns = {3}, .rows = 1};
    rows builder = bound_begin();
    rows_begin(&builder, 1);
    rows_text_data(&builder, 1, core_str_from_cstr("Ash"));
    rows_text_data(&builder, 2, core_str_from_cstr("marked"));
    CHECK_EQ_STR(test, bound_written(&builder, &table, &bound), "[{\"who\":\"Ash\"}]");
    CHECK(test, rows_bound_misses(&table, &bound));
    bound.columns[0] = 1;
    CHECK(test, !rows_bound_misses(&table, &bound));
}

CTEST_SUITE("rows_bound", {"forty_rows_of_sixty_columns_give_only_the_five_that_are_bound", t_forty_rows_of_sixty_columns_give_only_the_five_that_are_bound},
            {"with_every_column_the_rows_are_the_ones_of_the_whole_answer", t_with_every_column_the_rows_are_the_ones_of_the_whole_answer},
            {"a_class_left_out_is_nowhere_and_is_told", t_a_class_left_out_is_nowhere_and_is_told},
            {"only_the_kept_rows_are_written_and_never_more_than_sixty_four", t_only_the_kept_rows_are_written_and_never_more_than_sixty_four},
            {"a_column_past_the_hundred_and_twenty_eighth_is_never_written", t_a_column_past_the_hundred_and_twenty_eighth_is_never_written},
            {"a_list_is_there_only_when_something_in_it_is_bound", t_a_list_is_there_only_when_something_in_it_is_bound},
            {"a_bound_word_is_the_word_of_the_text", t_a_bound_word_is_the_word_of_the_text},
            {"without_data_or_room_nothing_is_said_to_be_written", t_without_data_or_room_nothing_is_said_to_be_written},
            {"a_column_that_tells_no_class_is_left_out_and_told", t_a_column_that_tells_no_class_is_left_out_and_told})
