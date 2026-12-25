#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

enum { GET_TEST_TAIL = 65488, GET_TEST_PLAIN = 1024, GET_TEST_BODY = 16384 };

static const uint64_t get_test_page_conn = 13835058055282163719u;

static unsigned char get_test_tail[GET_TEST_TAIL];
static char get_test_plain[GET_TEST_PLAIN];
static char get_test_body[GET_TEST_BODY];
static char get_test_digits[ROWS_DIGITS_BYTES];
static char get_test_text[4096];
static char get_test_steps[1024];
static char get_test_want[1024];
static char get_test_json[8192];

typedef struct get_test_pair_input {
    const knowhow_columns_detail *detail;
    const knowhow_columns_link_item *link;
} get_test_pair_input;

static void knowhow_columns_get_test_fill_detail(rows *builder, const void *subject) {
    knowhow_columns_put_detail(builder, subject);
}

static bool knowhow_columns_get_test_run(const knowhow_columns_detail *detail, rows_data *data, rows_place *place) {
    rows_reply reply = {.fill_data = knowhow_columns_get_test_fill_detail, .subject = detail, .table = &knowhow_columns_get_table};
    call_reply fixed = {0};
    rows_place bad = {0};
    uint32_t bytes = rows_prepare(&reply, get_test_page_conn, &fixed);
    if (fixed.overflow != 0u || fixed.is_error != 0u || bytes > sizeof get_test_tail) return false;
    rows_fill_asked(&reply, &fixed, get_test_tail);
    if (!rows_data_open(data, get_test_tail, bytes, &knowhow_columns_get_table)) return false;
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    *place = (rows_place){0};
    return rows_data_next(data, place);
}

static core_str_t knowhow_columns_get_test_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), get_test_digits);
}

static bool knowhow_columns_get_test_cell_is(const rows_data *data, rows_place place, const char *name, const char *want) {
    core_str_t got = knowhow_columns_get_test_cell(data, place, name);
    return got.ptr != NULL && core_str_eq(got, core_str_from_cstr(want));
}

static void knowhow_columns_get_test_check_shared(ctest_t *test) {
    CHECK_EQ_U64(test, knowhow_columns_list_table.column_count, 14);
    for (uint32_t index = 0; index < 14u; index++) {
        const rows_field *list_col = &knowhow_columns_list_table.columns[index];
        const rows_field *get_col = &knowhow_columns_get_table.columns[index];
        CHECK_EQ_STR(test, get_col->name, list_col->name);
        CHECK_EQ_U64(test, get_col->shape, list_col->shape);
        CHECK_EQ_U64(test, get_col->key, list_col->key);
        CHECK_EQ_U64(test, get_col->kind, list_col->kind);
        CHECK_EQ_U64(test, get_col->rank, list_col->rank);
        CHECK_EQ_U64(test, get_col->class, list_col->class);
        CHECK_EQ_U64(test, get_col->words_of, list_col->words_of);
        CHECK_EQ_STR(test, get_col->label, list_col->label);
    }
}

static void knowhow_columns_get_test_check_extra_cols(ctest_t *test) {
    static const char *const names[9] = {"state", "state_words", "checked_on", "checked_version", "checked_by", "readers",
                                         "may_change", "pieces", "next"};
    static const char *const labels[9] = {"State", "State", "Checked on", "Checked at version", "Checked by", "Marked read by",
                                          "May change", "Pieces", "Next piece"};
    static const uint8_t kinds[9] = {10, 1, 7, 5, 1, 1, 4, 5, 5};
    static const uint8_t ranks[9] = {1, 1, 2, 3, 3, 3, 3, 3, 3};
    static const uint8_t classes[9] = {1, 1, 1, 1, 2, 2, 1, 1, 1};
    static const uint8_t words_of[9] = {0, 12, 0, 0, 0, 0, 0, 0, 0};
    for (uint32_t index = 0; index < 9u; index++) {
        const rows_field *col = &knowhow_columns_get_table.columns[14u + index];
        CHECK_EQ_STR(test, col->name, names[index]);
        CHECK_EQ_STR(test, col->label, labels[index]);
        CHECK_EQ_U64(test, col->kind, kinds[index]);
        CHECK_EQ_U64(test, col->rank, ranks[index]);
        CHECK_EQ_U64(test, col->class, classes[index]);
        CHECK_EQ_U64(test, col->words_of, words_of[index]);
        CHECK_EQ_U64(test, col->shape, KNOWHOW_COLUMNS_SHAPE_ARTICLE);
    }
}

static void knowhow_columns_get_test_check_lists(ctest_t *test) {
    static const char *const list_names[4] = {"text", "heading", "body", "links"};
    static const uint16_t shapes[4] = {3, 4, 5, 6};
    static const uint16_t parents[4] = {2, 3, 3, 2};
    CHECK_EQ_U64(test, knowhow_columns_get_table.list_count, 4);
    for (uint32_t index = 0; index < 4u; index++) {
        const rows_list *list = &knowhow_columns_get_table.lists[index];
        CHECK_EQ_STR(test, list->name, list_names[index]);
        CHECK_EQ_U64(test, list->shape, shapes[index]);
        CHECK_EQ_U64(test, list->parent, parents[index]);
    }
}

static void knowhow_columns_get_test_table_meta(ctest_t *test) {
    CHECK(test, rows_table_sound(&knowhow_columns_get_table) && rows_table_told(&knowhow_columns_get_table));
    CHECK_EQ_U64(test, knowhow_columns_get_table.column_count, 33);
    CHECK_EQ_U64(test, knowhow_columns_get_table.shape, 2);
    knowhow_columns_get_test_check_shared(test);
    knowhow_columns_get_test_check_extra_cols(test);
    knowhow_columns_get_test_check_lists(test);
    CHECK_EQ_STR(test, knowhow_columns_get_table.columns[25].label, "Heading");
    CHECK_EQ_STR(test, knowhow_columns_get_table.columns[27].label, "Text");
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[25].rank, 1);
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[27].rank, 1);
    CHECK_EQ_STR(test, knowhow_columns_get_table.columns[31].name, "state");
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[31].kind, ROWS_COLUMN_STATE);
    CHECK_EQ_STR(test, knowhow_columns_get_table.columns[32].name, "state_words");
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[32].kind, ROWS_COLUMN_WORDS);
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[32].words_of, knowhow_columns_get_table.columns[31].key);
    CHECK_EQ_STR(test, knowhow_columns_get_table.columns[32].label, knowhow_columns_get_table.columns[31].label);
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[32].rank, knowhow_columns_get_table.columns[31].rank);
    CHECK_EQ_U64(test, knowhow_columns_get_table.columns[32].class, knowhow_columns_get_table.columns[31].class);
}

static void knowhow_columns_get_test_readers_400(ctest_t *test) {
    static char store[420];
    static char name_buf[200];
    core_buf_t buffer;
    CHECK(test, core_buf_init(&buffer, store, sizeof store));
    memset(name_buf, 'A', 199);
    name_buf[199] = 0;
    CHECK(test, knowhow_columns_add_reader(&buffer, (core_str_t){name_buf, 199}, 1));
    CHECK(test, knowhow_columns_add_reader(&buffer, (core_str_t){name_buf, 199}, 2));
    CHECK_EQ_U64(test, core_buf_len(&buffer), 400);
    CHECK(test, !knowhow_columns_add_reader(&buffer, core_str_from_cstr("B"), 3));
    CHECK(test, core_buf_init(&buffer, store, sizeof store));
    CHECK(test, knowhow_columns_add_reader(&buffer, (core_str_t){NULL, 0}, 42));
    CHECK_EQ_STR(test, core_buf_cstr(&buffer), "person 42");
    CHECK(test, !knowhow_columns_add_reader(NULL, core_str_from_cstr("A"), 1));
}

static knowhow_columns_detail knowhow_columns_get_test_base(const knowhow_columns_article *article) {
    return (knowhow_columns_detail){
        .article = article,
        .plain_buf = get_test_plain,
        .plain_room = sizeof get_test_plain,
    };
}

static void knowhow_columns_get_test_prefixes_and_empty(ctest_t *test) {
    knowhow_columns_article article = {.article = 7, .version = 1, .editor = 1, .changed_day = 20000, .has_text = 1,
                                       .title = core_str_from_cstr("Guide")};
    knowhow_columns_detail detail = knowhow_columns_get_test_base(&article);
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = get_test_text, .capacity = sizeof get_test_text, .broken = core_str_from_cstr("?")};
    detail.steps = core_str_from_cstr("Open door\nLock");
    detail.body = core_str_from_cstr("# Title\n\n- Bullet\n\n3. Numbered\n\n****\n\nPlain **bold**\n\n****");
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "8"));
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "next").ptr == NULL);
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "may_change", "0"));
    (void)words;
    CHECK_EQ_U64(test, rows_data_rest(&data, place, KNOWHOW_COLUMNS_SHAPE_PIECE), 0);
}

static void knowhow_columns_get_test_budget_2400_and_2401(ctest_t *test) {
    knowhow_columns_article article = {.article = 8, .version = 1, .editor = 1, .changed_day = 20000, .has_text = 1,
                                       .title = core_str_from_cstr("Size")};
    knowhow_columns_detail detail = knowhow_columns_get_test_base(&article);
    rows_data data;
    rows_place place = {0};
    size_t used = 0;
    for (uint32_t block = 0; block < 3u; block++) {
        memset(get_test_body + used, 'x', 800);
        used += 800;
        memcpy(get_test_body + used, "\n\n", 2);
        used += 2;
    }
    detail.body = (core_str_t){get_test_body, used - 2u};
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "3"));
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "next").ptr == NULL);
    get_test_body[used] = 'y';
    detail.body = (core_str_t){get_test_body, used + 1u};
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "4"));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "next", "3"));
}

static void knowhow_columns_get_test_40_and_41_pieces(ctest_t *test) {
    knowhow_columns_article article = {.article = 9, .version = 1, .editor = 1, .changed_day = 20000, .has_text = 1,
                                       .title = core_str_from_cstr("Many")};
    knowhow_columns_detail detail = knowhow_columns_get_test_base(&article);
    rows_data data;
    rows_place place = {0};
    size_t used = 0;
    for (uint32_t item = 0; item < 40u; item++) {
        used += (size_t)snprintf(get_test_body + used, sizeof get_test_body - used, "p%u\n\n", item);
    }
    detail.body = (core_str_t){get_test_body, used - 2u};
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "40"));
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "next").ptr == NULL);
    used += (size_t)snprintf(get_test_body + used, sizeof get_test_body - used, "last");
    detail.body = (core_str_t){get_test_body, used};
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "41"));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "next", "40"));
}

static void knowhow_columns_get_test_steps_from_render(rows *builder, const void *subject) {
    knowhow_columns_put_steps_from(builder, subject);
}

static void knowhow_columns_get_test_steps_from(ctest_t *test) {
    knowhow_columns_steps_at at_step = {.steps = core_str_from_cstr("Alpha\nBeta\nGamma"), .start = 6, .number = 2, .continued = 0};
    rows_reply reply = {.fill = knowhow_columns_get_test_steps_from_render, .subject = &at_step};
    call_reply fixed = {0};
    core_buf_t buffer;
    uint32_t bytes = rows_prepare(&reply, 1, &fixed);
    rows_fill_asked(&reply, &fixed, get_test_tail);
    CHECK(test, core_buf_init(&buffer, get_test_text, sizeof get_test_text));
    CHECK_EQ_I64(test, rows_render(get_test_tail, bytes, &buffer), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&buffer), "Steps:\n2. Beta\n3. Gamma\n");
    at_step.continued = 1;
    bytes = rows_prepare(&reply, 1, &fixed);
    rows_fill_asked(&reply, &fixed, get_test_tail);
    CHECK(test, core_buf_init(&buffer, get_test_text, sizeof get_test_text));
    CHECK_EQ_I64(test, rows_render(get_test_tail, bytes, &buffer), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&buffer), "Steps:\nBeta\n3. Gamma\n");
    knowhow_columns_put_detail(NULL, NULL);
    knowhow_columns_put_link_row(NULL, NULL);
    knowhow_columns_put_steps_from(NULL, NULL);
}

static core_str_t knowhow_columns_get_test_keep(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool knowhow_columns_get_test_write_json(const rows_data *data, rows_place place) {
    rows_words words = {.place = get_test_text, .capacity = sizeof get_test_text, .shown = knowhow_columns_get_test_keep,
                        .broken = core_str_from_cstr("?")};
    core_buf_t buffer;
    json_writer_t writer;
    if (!core_buf_init(&buffer, get_test_json, sizeof get_test_json) || !json_w_init(&writer, &buffer)) return false;
    if (!rows_data_write(data, place, &words, &writer) || !json_w_done(&writer)) return false;
    return true;
}

static const char *knowhow_columns_get_test_next_words(const char *cursor, char *out, size_t room) {
    const char *found = strstr(cursor, "\"words\":\"");
    const char *start = NULL;
    const char *close = NULL;
    size_t length = 0;
    if (found == NULL) return NULL;
    start = found + 9;
    close = strchr(start, '"');
    if (close == NULL) return NULL;
    length = (size_t)(close - start);
    if (length >= room) return NULL;
    memcpy(out, start, length);
    out[length] = 0;
    return close + 1;
}

static void knowhow_columns_get_test_make_expected(char *out, const char *prefix, int fill, size_t count) {
    size_t head = strlen(prefix);
    memcpy(out, prefix, head);
    memset(out + head, fill, count);
    out[head + count] = 0;
}

static void knowhow_columns_get_test_seed_continued(knowhow_columns_detail *detail) {
    size_t used = 0;
    memset(get_test_steps, 'A', 800);
    memset(get_test_steps + 800, 'B', 100);
    memcpy(get_test_steps + 900, "\nSecond", 8);
    detail->steps = core_str_from_cstr(get_test_steps);
    memcpy(get_test_body + used, "7. ", 3);
    used += 3;
    memset(get_test_body + used, 'N', 800);
    used += 800;
    memset(get_test_body + used, 'M', 50);
    used += 50;
    memcpy(get_test_body + used, "\n\n- ", 4);
    used += 4;
    memset(get_test_body + used, 'D', 800);
    used += 800;
    memset(get_test_body + used, 'E', 40);
    used += 40;
    get_test_body[used] = 0;
    detail->body = (core_str_t){get_test_body, used};
}

static const char *knowhow_columns_get_test_expect_words(ctest_t *test, const char *cursor, const char *want) {
    const char *next = cursor == NULL ? NULL : knowhow_columns_get_test_next_words(cursor, get_test_text, sizeof get_test_text);
    CHECK(test, next != NULL && strcmp(get_test_text, want) == 0);
    return next;
}

static void knowhow_columns_get_test_check_page_one(ctest_t *test, const char *cursor) {
    knowhow_columns_get_test_make_expected(get_test_want, "1. ", 'A', 800);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    knowhow_columns_get_test_make_expected(get_test_want, "", 'B', 100);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, "2. Second");
    knowhow_columns_get_test_make_expected(get_test_want, "7. ", 'N', 800);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    knowhow_columns_get_test_make_expected(get_test_want, "", 'M', 50);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    CHECK(test, cursor != NULL && strstr(cursor, "\"words\":\"") == NULL);
}

static void knowhow_columns_get_test_check_page_two(ctest_t *test, const char *cursor) {
    knowhow_columns_get_test_make_expected(get_test_want, "- ", 'D', 800);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    knowhow_columns_get_test_make_expected(get_test_want, "", 'E', 40);
    cursor = knowhow_columns_get_test_expect_words(test, cursor, get_test_want);
    CHECK(test, cursor != NULL && strstr(cursor, "\"words\":\"") == NULL);
}

static void knowhow_columns_get_test_long_continued(ctest_t *test) {
    knowhow_columns_article article = {.article = 11, .version = 1, .editor = 1, .changed_day = 20000, .has_text = 1,
                                       .title = core_str_from_cstr("Long")};
    knowhow_columns_detail detail = knowhow_columns_get_test_base(&article);
    rows_data data;
    rows_place place = {0};
    knowhow_columns_get_test_seed_continued(&detail);
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "7"));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "next", "5"));
    CHECK(test, knowhow_columns_get_test_write_json(&data, place));
    knowhow_columns_get_test_check_page_one(test, get_test_json);
    detail.start_piece = 5;
    CHECK(test, knowhow_columns_get_test_run(&detail, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "pieces", "7"));
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "next").ptr == NULL);
    CHECK(test, knowhow_columns_get_test_write_json(&data, place));
    knowhow_columns_get_test_check_page_two(test, get_test_json);
}

static bool knowhow_columns_get_test_key_char(char letter) {
    if (letter >= 'a' && letter <= 'z') return true;
    if (letter >= '0' && letter <= '9') return true;
    return letter == '_';
}

static bool knowhow_columns_get_test_key_valid(core_str_t key) {
    if (key.ptr == NULL || key.len == 0u) return false;
    if (key.ptr[0] < 'a' || key.ptr[0] > 'z') return false;
    for (size_t pos = 1; pos < key.len; pos++) {
        if (!knowhow_columns_get_test_key_char(key.ptr[pos])) return false;
    }
    return true;
}

static void knowhow_columns_get_test_fill_with_link(rows *builder, const void *subject) {
    const get_test_pair_input *input = subject;
    knowhow_columns_put_detail(builder, input->detail);
    knowhow_columns_put_link_row(builder, input->link);
}

static bool knowhow_columns_get_test_run_pair(const get_test_pair_input *input, rows_data *data, rows_place *place) {
    rows_reply reply = {.fill_data = knowhow_columns_get_test_fill_with_link, .subject = input, .table = &knowhow_columns_get_table};
    call_reply fixed = {0};
    rows_place bad = {0};
    uint32_t bytes = rows_prepare(&reply, get_test_page_conn, &fixed);
    if (fixed.overflow != 0u || fixed.is_error != 0u || bytes > sizeof get_test_tail) return false;
    rows_fill_asked(&reply, &fixed, get_test_tail);
    if (!rows_data_open(data, get_test_tail, bytes, &knowhow_columns_get_table)) return false;
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    *place = (rows_place){0};
    return rows_data_next(data, place);
}

static void knowhow_columns_get_test_check_links_json(ctest_t *test, const char *needle) {
    const char *links_json = strstr(get_test_json, "\"links\":");
    CHECK(test, links_json != NULL);
    if (links_json == NULL) return;
    if (needle == NULL) {
        CHECK(test, strstr(links_json, "\"state\":") == NULL);
        CHECK(test, strstr(links_json, "\"state_words\":") == NULL);
        return;
    }
    CHECK(test, strstr(links_json, needle) != NULL);
}

static void knowhow_columns_get_test_state_pairs(ctest_t *test) {
    knowhow_columns_article article = {.article = 12, .version = 1, .editor = 1, .changed_day = 20000, .has_text = 1,
                                       .title = core_str_from_cstr("State")};
    knowhow_columns_detail detail = knowhow_columns_get_test_base(&article);
    knowhow_columns_link_item link = {.title = core_str_from_cstr("Other"), .article = 13, .has_text = 1, .archived = 0};
    get_test_pair_input input = {.detail = &detail, .link = &link};
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_columns_get_test_run_pair(&input, &data, &place));
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "state").ptr == NULL);
    CHECK(test, knowhow_columns_get_test_cell(&data, place, "state_words").ptr == NULL);
    CHECK(test, knowhow_columns_get_test_write_json(&data, place));
    knowhow_columns_get_test_check_links_json(test, NULL);
    detail.archived = 1;
    link.archived = 1;
    CHECK(test, knowhow_columns_get_test_run_pair(&input, &data, &place));
    CHECK(test, knowhow_columns_get_test_key_valid(knowhow_columns_get_test_cell(&data, place, "state")));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "state", "archived"));
    CHECK(test, knowhow_columns_get_test_cell_is(&data, place, "state_words", "Archived"));
    CHECK(test, knowhow_columns_get_test_write_json(&data, place));
    knowhow_columns_get_test_check_links_json(test, "\"state\":\"archived\",\"state_words\":\"Archived\"");
}

CTEST_SUITE("knowhow_columns_get", {"table_meta", knowhow_columns_get_test_table_meta},
            {"readers_400", knowhow_columns_get_test_readers_400},
            {"prefixes_and_empty", knowhow_columns_get_test_prefixes_and_empty},
            {"budget_2400_and_2401", knowhow_columns_get_test_budget_2400_and_2401},
            {"40_and_41_pieces", knowhow_columns_get_test_40_and_41_pieces},
            {"steps_from", knowhow_columns_get_test_steps_from},
            {"long_continued", knowhow_columns_get_test_long_continued},
            {"state_pairs", knowhow_columns_get_test_state_pairs})
