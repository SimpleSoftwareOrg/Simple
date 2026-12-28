#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

enum {
    LINES_ARTICLE = 105,
    LINES_ALL_BYTES = 24576,
    LINES_KEPT_BYTES = 16384,
    LINES_CELL_BYTES = 1024,
    LINES_VISITS = 40,
    LINES_CELL_ROOM = 4096
};

static knowhow_world lines_world;
static unsigned char lines_place[ROWS_TAIL_MAX];
static char lines_body[LINES_ALL_BYTES];
static char lines_read[LINES_ALL_BYTES];
static char lines_json[LINES_ALL_BYTES];
static char lines_cells[LINES_CELL_ROOM];
static unsigned char lines_arena[262144];
static core_arena_t lines_store;
static uint32_t lines_from;
static uint32_t lines_visits;
static uint32_t lines_rows;

static core_str_t lines_keep(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void lines_open(const char *body, const char *steps) {
    knowhow_world_text_spec spec = {"Long manual", body, steps, "", LINES_ARTICLE, 1};
    knowhow_world_reset(&lines_world);
    (void)knowhow_world_add_article(&lines_world, LINES_ARTICLE, KNOWHOW_ACCESS_STAFF, knowhow_world_time_us);
    knowhow_world_set_text(&lines_world, &spec);
    memset(lines_read, 0, sizeof lines_read);
    lines_from = 0;
    lines_visits = 0;
    lines_rows = 0;
}

static const json_value_t *lines_written(const rows_data *data, rows_place place) {
    rows_words words = {.place = lines_cells, .capacity = sizeof lines_cells, .shown = lines_keep, .broken = core_str_from_cstr("(broken)")};
    core_buf_t out;
    json_writer_t writer;
    const json_value_t *root = NULL;
    if (!core_buf_init(&out, lines_json, sizeof lines_json) || !json_w_init(&writer, &out)) return NULL;
    if (!rows_data_write(data, place, &words, &writer) || core_buf_len(&out) > LINES_KEPT_BYTES) return NULL;
    if (!core_arena_init(&lines_store, lines_arena, sizeof lines_arena)) return NULL;
    return json_parse(&lines_store, core_buf_str(&out), NULL, &root, NULL) == JSON_OK ? root : NULL;
}

static bool lines_add(core_str_t cell) {
    size_t used = strlen(lines_read);
    if (cell.len == 0u || cell.len > LINES_CELL_BYTES || memchr(cell.ptr, '\n', cell.len) != NULL) return false;
    if (used + cell.len + 2u > sizeof lines_read) return false;
    memcpy(lines_read + used, cell.ptr, cell.len);
    lines_read[used + cell.len] = '\n';
    return true;
}

static bool lines_kept(const json_value_t *root) {
    const json_value_t *cards = json_obj_get(root, core_str_from_cstr("text_card"));
    const json_value_t *text = json_len(cards) > 0 ? json_obj_get(json_at(cards, 0), core_str_from_cstr("text")) : NULL;
    for (size_t index = 0; index < json_len(text); index++) {
        core_str_t cell = {0};
        if (!json_get_str(json_obj_get(json_at(text, index), core_str_from_cstr("words")), &cell) || !lines_add(cell)) return false;
        lines_rows++;
    }
    return json_len(cards) <= 1u && json_len(text) <= ROWS_PAGE_ROWS;
}

static void lines_way(const json_value_t *root, const char *title, core_str_t *link) {
    const json_value_t *ways = json_obj_get(root, core_str_from_cstr("ways"));
    for (size_t index = 0; index < json_len(ways); index++) {
        core_str_t words = {0};
        (void)json_get_str(json_obj_get(json_at(ways, index), core_str_from_cstr("title")), &words);
        if (core_str_eq(words, core_str_from_cstr(title))) (void)json_get_str(json_obj_get(json_at(ways, index), core_str_from_cstr("open")), link);
    }
}

static bool lines_look(core_str_t *onward, core_str_t *first) {
    knowhow_keep_read read = knowhow_world_read(&lines_world, KNOWHOW_WORLD_STAFF, LINES_ARTICLE, 40);
    rows_data data;
    rows_place place = {0};
    uint32_t bytes = 0;
    read.line = lines_from;
    read.begun = lines_from > 0u ? 1u : 0u;
    *onward = (core_str_t){0};
    *first = (core_str_t){0};
    if (!knowhow_keep_article_collect(&read, lines_place, sizeof lines_place, &bytes)) return false;
    if (!knowhow_world_open_clean(&knowhow_keep_page_table, lines_place, bytes, &data) || !rows_data_next(&data, &place)) return false;
    const json_value_t *root = lines_written(&data, place);
    if (root == NULL || !lines_kept(root)) return false;
    lines_way(root, "Read on", onward);
    lines_way(root, "From the beginning", first);
    return true;
}

static bool lines_read_on(core_str_t link) {
    static const char lead[] = "article:";
    knowhow_keep_read read = {0};
    if (link.len < sizeof lead || memcmp(link.ptr, lead, sizeof lead - 1u) != 0) return false;
    core_str_t thing = {link.ptr + sizeof lead - 1u, link.len - sizeof lead + 1u};
    if (!knowhow_keep_from_text(thing, &read) || read.article != LINES_ARTICLE || read.line != lines_rows || read.begun != 1u) return false;
    lines_from = read.line;
    return true;
}

static bool lines_read_all(void) {
    for (; lines_visits < LINES_VISITS; lines_visits++) {
        core_str_t onward;
        core_str_t first;
        bool later = lines_from > 0u;
        if (!lines_look(&onward, &first) || later != core_str_eq(first, core_str_from_cstr("article:105"))) return false;
        if (onward.len == 0u) {
            lines_visits++;
            return true;
        }
        if (!lines_read_on(onward)) return false;
    }
    return false;
}

static void lines_test_each_line_is_a_row(ctest_t *test) {
    lines_open("# Opening\n\none\ntwo **bold**\r\nthree\n\n- a point\n7. a number\n\nlast", "Lights on\nTill on");
    CHECK(test, lines_read_all());
    CHECK_EQ_STR(test, lines_read, "1. Lights on\n2. Till on\nOpening\none\ntwo bold\nthree\n- a point\n7. a number\nlast\n");
    CHECK_EQ_U64(test, lines_visits, 1);
}

static void lines_fill(uint32_t lines, uint32_t words) {
    size_t used = 0;
    memset(lines_body, 0, sizeof lines_body);
    for (uint32_t line = 0; line < lines; line++) {
        used += (size_t)snprintf(lines_body + used, sizeof lines_body - used, "Line %u", line + 1u);
        for (uint32_t word = 0; word < words; word++) used += (size_t)snprintf(lines_body + used, sizeof lines_body - used, " w%u", word);
        used += (size_t)snprintf(lines_body + used, sizeof lines_body - used, "\n");
    }
}

static void lines_check_whole(ctest_t *test, uint32_t visits) {
    lines_open(lines_body, "");
    CHECK(test, lines_read_all());
    CHECK_EQ_U64(test, lines_visits, visits);
    CHECK_EQ_U64(test, strlen(lines_read), strlen(lines_body));
    CHECK(test, strcmp(lines_read, lines_body) == 0);
}

static void lines_test_a_long_article_is_read_to_its_end(ctest_t *test) {
    lines_fill(90, 20);
    CHECK(test, strlen(lines_body) > 6000u);
    lines_check_whole(test, 3);
    lines_fill(20, 100);
    CHECK(test, strlen(lines_body) > 7500u);
    lines_check_whole(test, 2);
    lines_fill(40, 1);
    lines_check_whole(test, 1);
    lines_fill(41, 1);
    lines_check_whole(test, 2);
}

static void lines_test_a_paragraph_without_breaks_is_cut_at_a_sentence(ctest_t *test) {
    size_t used = 0;
    memset(lines_body, 0, sizeof lines_body);
    while (used < 9000u) used += (size_t)snprintf(lines_body + used, sizeof lines_body - used, "Rinse the glass, then count to %u. ", (uint32_t)used);
    lines_open(lines_body, "");
    CHECK(test, lines_read_all());
    CHECK_EQ_U64(test, lines_visits, 2);
    CHECK(test, lines_rows >= 12u && lines_rows <= 14u);
    for (size_t place = 0; lines_read[place] != 0; place++) {
        if (lines_read[place] == '\n') lines_read[place] = ' ';
    }
    CHECK_EQ_U64(test, strlen(lines_read), strlen(lines_body));
    CHECK(test, strcmp(lines_read, lines_body) == 0);
}

static void lines_test_a_line_past_the_end_starts_again(ctest_t *test) {
    core_str_t onward;
    core_str_t first;
    lines_open("one\ntwo", "");
    lines_from = 2;
    CHECK(test, lines_look(&onward, &first) && first.len == 0u);
    CHECK_EQ_STR(test, lines_read, "one\ntwo\n");
    lines_open("one\ntwo", "");
    lines_from = 1;
    CHECK(test, lines_look(&onward, &first) && first.len > 0u);
    CHECK_EQ_STR(test, lines_read, "two\n");
}

CTEST_SUITE("knowhow_keep_lines",
            {"each_line_is_a_row", lines_test_each_line_is_a_row},
            {"a_long_article_is_read_to_its_end", lines_test_a_long_article_is_read_to_its_end},
            {"a_paragraph_without_breaks_is_cut_at_a_sentence", lines_test_a_paragraph_without_breaks_is_cut_at_a_sentence},
            {"a_line_past_the_end_starts_again", lines_test_a_line_past_the_end_starts_again})
