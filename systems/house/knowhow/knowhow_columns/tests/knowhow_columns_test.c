#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

enum { COLUMNS_TAIL_ROOM = 65488, COLUMNS_TITLE_LEN = 160 };

static const uint64_t columns_page_conn = 13835058055282163719u;
static const int64_t columns_base_us = 1797000000000000;

static unsigned char columns_tail[COLUMNS_TAIL_ROOM];
static char columns_digits[ROWS_DIGITS_BYTES];
static char columns_tags_buf[256];
static char columns_title_buf[COLUMNS_TITLE_LEN + 1];
static char columns_slice_buf[420];

static void knowhow_columns_test_fill_article(rows *builder, const void *subject) {
    knowhow_columns_put_article(builder, subject);
}

static void knowhow_columns_test_fill_hit(rows *builder, const void *subject) {
    knowhow_columns_put_hit(builder, subject);
}

static bool knowhow_columns_test_run_article(const knowhow_columns_article *row, rows_data *data, rows_place *place) {
    rows_reply reply = {.fill_data = knowhow_columns_test_fill_article, .subject = row, .table = &knowhow_columns_list_table};
    call_reply fixed = {0};
    rows_place bad = {0};
    uint32_t bytes = rows_prepare(&reply, columns_page_conn, &fixed);
    if (fixed.overflow != 0u || fixed.is_error != 0u || bytes > sizeof columns_tail) return false;
    rows_fill_asked(&reply, &fixed, columns_tail);
    if (!rows_data_open(data, columns_tail, bytes, &knowhow_columns_list_table)) return false;
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    *place = (rows_place){0};
    return rows_data_next(data, place);
}

static bool knowhow_columns_test_run_hit(const knowhow_columns_hit *row, rows_data *data, rows_place *place) {
    rows_reply reply = {.fill_data = knowhow_columns_test_fill_hit, .subject = row, .table = &knowhow_columns_found_table};
    call_reply fixed = {0};
    rows_place bad = {0};
    uint32_t bytes = rows_prepare(&reply, columns_page_conn, &fixed);
    if (fixed.overflow != 0u || fixed.is_error != 0u || bytes > sizeof columns_tail) return false;
    rows_fill_asked(&reply, &fixed, columns_tail);
    if (!rows_data_open(data, columns_tail, bytes, &knowhow_columns_found_table)) return false;
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    *place = (rows_place){0};
    return rows_data_next(data, place);
}

static core_str_t knowhow_columns_test_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), columns_digits);
}

static bool knowhow_columns_test_cell_is(const rows_data *data, rows_place place, const char *name, const char *want) {
    core_str_t got = knowhow_columns_test_cell(data, place, name);
    return got.ptr != NULL && core_str_eq(got, core_str_from_cstr(want));
}

static knowhow_columns_article knowhow_columns_test_base_article(void) {
    return (knowhow_columns_article){.article = 42, .version = 3, .editor = 12,
                                     .changed_day = knowhow_columns_today(columns_base_us)};
}

typedef struct knowhow_columns_test_state_want {
    const char *key_col;
    const char *words_col;
    const char *want_key;
    const char *want_words;
} knowhow_columns_test_state_want;

static bool knowhow_columns_test_key_char(char letter) {
    if (letter >= 'a' && letter <= 'z') return true;
    if (letter >= '0' && letter <= '9') return true;
    return letter == '_';
}

static bool knowhow_columns_test_key_valid(core_str_t key) {
    if (key.ptr == NULL || key.len == 0u) return false;
    if (key.ptr[0] < 'a' || key.ptr[0] > 'z') return false;
    for (size_t pos = 1; pos < key.len; pos++) {
        if (!knowhow_columns_test_key_char(key.ptr[pos])) return false;
    }
    return true;
}

static void knowhow_columns_test_check_pair(ctest_t *test, const rows_data *data, rows_place place,
                                            knowhow_columns_test_state_want want) {
    core_str_t key = knowhow_columns_test_cell(data, place, want.key_col);
    core_str_t words = knowhow_columns_test_cell(data, place, want.words_col);
    CHECK(test, (key.ptr != NULL) == (words.ptr != NULL));
    if (want.want_key == NULL) {
        CHECK(test, key.ptr == NULL && words.ptr == NULL);
        return;
    }
    CHECK(test, knowhow_columns_test_key_valid(key));
    CHECK(test, key.ptr != NULL && core_str_eq(key, core_str_from_cstr(want.want_key)));
    CHECK(test, words.ptr != NULL && core_str_eq(words, core_str_from_cstr(want.want_words)));
}

static void knowhow_columns_test_check_list_meta(ctest_t *test) {
    static const char *const list_names[14] = {"id", "open", "title", "tags", "access", "access_words", "changed", "by", "version",
                                               "check", "check_words", "read", "read_words", "for_whom"};
    static const char *const list_labels[14] = {"Number", "Open", "Article", "Tags", "For", "For", "Changed", "By", "Version",
                                                "Checked", "Checked", "Reading", "Reading", "Required for"};
    static const uint8_t list_kinds[14] = {2, 11, 1, 1, 10, 1, 7, 1, 5, 10, 1, 10, 1, 1};
    static const uint8_t list_ranks[14] = {3, 1, 1, 2, 2, 2, 2, 3, 3, 2, 2, 1, 1, 1};
    static const uint8_t list_classes[14] = {1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1};
    static const uint8_t list_words_of[14] = {0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 9, 0, 10, 0};
    CHECK(test, rows_table_sound(&knowhow_columns_list_table) && rows_table_told(&knowhow_columns_list_table));
    CHECK_EQ_U64(test, knowhow_columns_list_table.column_count, 14);
    for (uint32_t idx = 0; idx < 14u; idx++) {
        const rows_field *col = &knowhow_columns_list_table.columns[idx];
        CHECK_EQ_STR(test, col->name, list_names[idx]);
        CHECK_EQ_STR(test, col->label, list_labels[idx]);
        CHECK_EQ_U64(test, col->kind, list_kinds[idx]);
        CHECK_EQ_U64(test, col->rank, list_ranks[idx]);
        CHECK_EQ_U64(test, col->class, list_classes[idx]);
        CHECK_EQ_U64(test, col->words_of, list_words_of[idx]);
    }
}

static void knowhow_columns_test_table_meta(ctest_t *test) {
    static const char *const found_names[5] = {"id", "open", "title", "hits", "snippet"};
    static const char *const found_labels[5] = {"Number", "Open", "Article", "Found", "Text"};
    static const uint8_t found_kinds[5] = {2, 11, 1, 5, 1};
    static const uint8_t found_ranks[5] = {3, 1, 1, 2, 1};
    knowhow_columns_test_check_list_meta(test);
    CHECK(test, rows_table_sound(&knowhow_columns_found_table) && rows_table_told(&knowhow_columns_found_table));
    CHECK_EQ_U64(test, knowhow_columns_found_table.column_count, 5);
    for (uint32_t idx = 0; idx < 5u; idx++) {
        const rows_field *col = &knowhow_columns_found_table.columns[idx];
        CHECK_EQ_STR(test, col->name, found_names[idx]);
        CHECK_EQ_STR(test, col->label, found_labels[idx]);
        CHECK_EQ_U64(test, col->kind, found_kinds[idx]);
        CHECK_EQ_U64(test, col->rank, found_ranks[idx]);
        CHECK_EQ_U64(test, col->class, 1);
    }
}

static void knowhow_columns_test_check_base_off(ctest_t *test, const rows_data *data, rows_place place) {
    CHECK(test, knowhow_columns_test_cell_is(data, place, "id", "42"));
    CHECK(test, knowhow_columns_test_cell_is(data, place, "open", "article:42"));
    CHECK(test, knowhow_columns_test_cell_is(data, place, "title", "(text not available)"));
    CHECK(test, knowhow_columns_test_cell_is(data, place, "access", "staff"));
    CHECK(test, knowhow_columns_test_cell_is(data, place, "by", "person 12"));
    CHECK(test, knowhow_columns_test_cell_is(data, place, "version", "3"));
}

static void knowhow_columns_test_all_flags_off(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    knowhow_columns_test_check_base_off(test, &data, place);
    knowhow_columns_test_check_pair(test, &data, place, (knowhow_columns_test_state_want){"access", "access_words", "staff", "Staff"});
    CHECK(test, knowhow_columns_test_cell(&data, place, "tags").ptr == NULL);
    knowhow_columns_test_check_pair(test, &data, place, (knowhow_columns_test_state_want){"check", "check_words", NULL, NULL});
    knowhow_columns_test_check_pair(test, &data, place, (knowhow_columns_test_state_want){"read", "read_words", NULL, NULL});
    CHECK(test, knowhow_columns_test_cell(&data, place, "for_whom").ptr == NULL);
}

static void knowhow_columns_test_check_state_row(ctest_t *test, const knowhow_columns_article *row,
                                                 knowhow_columns_test_state_want want) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, knowhow_columns_test_run_article(row, &data, &place));
    knowhow_columns_test_check_pair(test, &data, place, want);
}

static void knowhow_columns_test_flag_access_and_check(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    knowhow_columns_test_state_want stale = {"check", "check_words", "not_checked", "Not checked for 180 days"};
    row.owners_only = 1;
    knowhow_columns_test_check_state_row(test, &row, (knowhow_columns_test_state_want){"access", "access_words", "owners_only", "Owners only"});
    row = knowhow_columns_test_base_article();
    row.checked = 1;
    knowhow_columns_test_check_state_row(test, &row, (knowhow_columns_test_state_want){"check", "check_words", "checked", "Checked"});
    row.stale = 1;
    knowhow_columns_test_check_state_row(test, &row, stale);
    row = knowhow_columns_test_base_article();
    row.stale = 1;
    knowhow_columns_test_check_state_row(test, &row, stale);
}

static void knowhow_columns_test_flag_read(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    row.read = 1;
    knowhow_columns_test_check_state_row(test, &row, (knowhow_columns_test_state_want){"read", "read_words", NULL, NULL});
    row.asked = 1;
    knowhow_columns_test_check_state_row(test, &row, (knowhow_columns_test_state_want){"read", "read_words", "read", "Read"});
    row.read = 0;
    knowhow_columns_test_check_state_row(test, &row, (knowhow_columns_test_state_want){"read", "read_words", "must_read", "Must read"});
}

static bool knowhow_columns_test_whom_is(const knowhow_columns_article *row, const char *want) {
    rows_data data;
    rows_place place = {0};
    return knowhow_columns_test_run_article(row, &data, &place) && knowhow_columns_test_cell_is(&data, place, "for_whom", want);
}

static void knowhow_columns_test_flag_whom_each(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    row.everyone = 1;
    CHECK(test, knowhow_columns_test_whom_is(&row, "everyone"));
    row = knowhow_columns_test_base_article();
    row.you = 1;
    CHECK(test, knowhow_columns_test_whom_is(&row, "you"));
    row = knowhow_columns_test_base_article();
    row.bar = 1;
    CHECK(test, knowhow_columns_test_whom_is(&row, "the bar"));
    row = knowhow_columns_test_base_article();
    row.door = 1;
    CHECK(test, knowhow_columns_test_whom_is(&row, "the door"));
    row = knowhow_columns_test_base_article();
    row.positions = 1;
    CHECK(test, knowhow_columns_test_whom_is(&row, "some positions"));
}

static void knowhow_columns_test_flag_whom_all_and_editor(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    rows_data data;
    rows_place place = {0};
    row.everyone = 1;
    row.you = 1;
    row.bar = 1;
    row.door = 1;
    row.positions = 1;
    row.editor_name = core_str_from_cstr("Olga Example");
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "for_whom", "everyone, you, the bar, the door, some positions"));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "by", "Olga Example"));
}

static void knowhow_columns_test_title_missing_and_160_break(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    rows_data data;
    rows_place place = {0};
    core_str_t got;
    row.title = core_str_from_cstr("Hidden");
    row.tags = core_str_from_cstr("bar");
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "title", "(text not available)"));
    CHECK(test, knowhow_columns_test_cell(&data, place, "tags").ptr == NULL);
    row.has_text = 1;
    row.title = core_str_from_cstr("");
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "title", "(text not available)"));
    memset(columns_title_buf, 'T', COLUMNS_TITLE_LEN);
    columns_title_buf[80] = '\n';
    columns_title_buf[COLUMNS_TITLE_LEN] = 0;
    row.title = (core_str_t){columns_title_buf, COLUMNS_TITLE_LEN};
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    got = knowhow_columns_test_cell(&data, place, "title");
    CHECK_EQ_U64(test, got.len, 160);
    if (got.len == 160u) {
        CHECK_EQ_U64(test, (unsigned char)got.ptr[80], '\n');
        CHECK_EQ_U64(test, (unsigned char)got.ptr[0], 'T');
        CHECK_EQ_U64(test, (unsigned char)got.ptr[159], 'T');
    }
}

static void knowhow_columns_test_fill_tag_sample(uint32_t last_len) {
    memset(columns_tags_buf, 'a', 60);
    columns_tags_buf[60] = ',';
    memset(columns_tags_buf + 61, 'b', 60);
    columns_tags_buf[121] = ',';
    memset(columns_tags_buf + 122, 'c', 60);
    columns_tags_buf[182] = ',';
    memset(columns_tags_buf + 183, 'd', last_len);
    columns_tags_buf[183u + last_len] = 0;
}

static void knowhow_columns_test_tags_240_and_241(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    rows_data data;
    rows_place place = {0};
    core_str_t got;
    row.has_text = 1;
    row.title = core_str_from_cstr("Tags");
    knowhow_columns_test_fill_tag_sample(54);
    row.tags = core_str_from_cstr(columns_tags_buf);
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    got = knowhow_columns_test_cell(&data, place, "tags");
    CHECK_EQ_U64(test, got.len, 240);
    knowhow_columns_test_fill_tag_sample(55);
    row.tags = core_str_from_cstr(columns_tags_buf);
    CHECK(test, knowhow_columns_test_run_article(&row, &data, &place));
    got = knowhow_columns_test_cell(&data, place, "tags");
    CHECK(test, got.ptr != NULL && got.len == 188u);
    if (got.ptr != NULL && got.len >= 4u) CHECK(test, memcmp(got.ptr + got.len - 4u, " ...", 4u) == 0);
}

static void knowhow_columns_test_stale_edges(ctest_t *test) {
    int32_t today = knowhow_columns_today(columns_base_us);
    CHECK(test, !knowhow_columns_stale(0, columns_base_us, today + 179));
    CHECK(test, knowhow_columns_stale(0, columns_base_us, today + 180));
    CHECK(test, !knowhow_columns_stale(today + 10, columns_base_us, today + 189));
    CHECK(test, knowhow_columns_stale(today + 10, columns_base_us, today + 190));
}

static void knowhow_columns_test_fill_cyrillic(void) {
    memset(columns_slice_buf, 'a', 100);
    columns_slice_buf[100] = 0;
    for (uint32_t pair = 0; pair < 50u; pair++) {
        columns_slice_buf[101u + pair * 2u] = '\xd0';
        columns_slice_buf[102u + pair * 2u] = '\x96';
    }
    columns_slice_buf[201] = 'a';
    columns_slice_buf[202] = 'X';
    columns_slice_buf[203] = 'a';
    for (uint32_t pair = 0; pair < 100u; pair++) {
        columns_slice_buf[204u + pair * 2u] = '\xd0';
        columns_slice_buf[205u + pair * 2u] = '\x96';
    }
    columns_slice_buf[404] = 0;
}

static bool knowhow_columns_test_bytes_eq(core_str_t got, size_t len, const char *head, const char *tail) {
    size_t head_len = strlen(head);
    size_t tail_len = strlen(tail);
    if (got.ptr == NULL || got.len != len || len < head_len || len < tail_len) return false;
    return memcmp(got.ptr, head, head_len) == 0 && memcmp(got.ptr + len - tail_len, tail, tail_len) == 0;
}

static void knowhow_columns_test_snippet_positions(ctest_t *test) {
    char text[200];
    knowhow_columns_hit hit = {.article = 7, .hits = 2, .has_text = 1, .title = core_str_from_cstr("Pos")};
    rows_data data;
    rows_place place = {0};
    memset(text, 'm', sizeof text);
    memcpy(text, "HEAD", 4);
    memcpy(text + 197, "END", 3);
    hit.slice = (core_str_t){text, sizeof text};
    hit.needle = core_str_from_cstr("HEAD");
    CHECK(test, knowhow_columns_test_run_hit(&hit, &data, &place));
    CHECK(test, knowhow_columns_test_bytes_eq(knowhow_columns_test_cell(&data, place, "snippet"), 123, "HEAD", "..."));
    hit.needle = core_str_from_cstr("END");
    CHECK(test, knowhow_columns_test_run_hit(&hit, &data, &place));
    CHECK(test, knowhow_columns_test_bytes_eq(knowhow_columns_test_cell(&data, place, "snippet"), 46, "...", "END"));
    hit.needle = core_str_from_cstr("NOHIT");
    CHECK(test, knowhow_columns_test_run_hit(&hit, &data, &place));
    CHECK(test, knowhow_columns_test_cell(&data, place, "snippet").ptr == NULL);
}

static bool knowhow_columns_test_border_clean(const char *slice, uint32_t start, uint32_t finish) {
    return ((unsigned char)slice[start] & 0xC0u) != 0x80u && ((unsigned char)slice[finish] & 0xC0u) != 0x80u;
}

static void knowhow_columns_test_snippet_cyrillic_borders(ctest_t *test) {
    uint32_t start = 0;
    uint32_t finish = 0;
    knowhow_columns_hit hit = {.article = 9, .hits = 1, .has_text = 1, .title = core_str_from_cstr("Cyr"),
                               .needle = core_str_from_cstr("X")};
    rows_data data;
    rows_place place = {0};
    knowhow_columns_test_fill_cyrillic();
    hit.slice = (core_str_t){columns_slice_buf, 404};
    CHECK(test, knowhow_columns_span(hit.slice, hit.needle, &start, &finish));
    CHECK(test, start > 0u && finish < 404u && finish - start == 119u);
    CHECK(test, knowhow_columns_test_border_clean(columns_slice_buf, start, finish));
    CHECK(test, knowhow_columns_test_run_hit(&hit, &data, &place));
    CHECK(test, knowhow_columns_test_bytes_eq(knowhow_columns_test_cell(&data, place, "snippet"), 125, "...", "..."));
}

static void knowhow_columns_test_null_and_no_text_hit(ctest_t *test) {
    knowhow_columns_article row = knowhow_columns_test_base_article();
    knowhow_columns_hit hit = {.article = 5, .hits = 1, .title = core_str_from_cstr("Ignored"),
                               .slice = core_str_from_cstr("Ignored"), .needle = core_str_from_cstr("Ignored")};
    rows_data data;
    rows_place place = {0};
    uint32_t start = 9;
    uint32_t finish = 9;
    rows_reply empty_article = {.fill_data = knowhow_columns_test_fill_article, .subject = NULL, .table = &knowhow_columns_list_table};
    rows_reply empty_hit = {.fill_data = knowhow_columns_test_fill_hit, .subject = NULL, .table = &knowhow_columns_found_table};
    call_reply fixed = {0};
    knowhow_columns_put_article(NULL, &row);
    knowhow_columns_put_hit(NULL, &hit);
    knowhow_columns_put_day(NULL, 1, 0);
    knowhow_columns_put_time(NULL, 1, 0);
    CHECK(test, !knowhow_columns_span((core_str_t){NULL, 0}, core_str_from_cstr("a"), &start, &finish));
    CHECK(test, !knowhow_columns_span(core_str_from_cstr("abc"), core_str_from_cstr("a"), NULL, &finish));
    CHECK(test, !knowhow_columns_span(core_str_from_cstr("abc"), core_str_from_cstr("a"), &start, NULL));
    CHECK(test, !knowhow_columns_span(core_str_from_cstr("abc"), core_str_from_cstr(""), &start, &finish));
    CHECK_EQ_U64(test, rows_prepare(&empty_article, columns_page_conn, &fixed), 0);
    CHECK_EQ_U64(test, rows_prepare(&empty_hit, columns_page_conn, &fixed), 0);
    CHECK(test, knowhow_columns_test_run_hit(&hit, &data, &place));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "title", "(text not available)"));
    CHECK(test, knowhow_columns_test_cell_is(&data, place, "hits", "1"));
    CHECK(test, knowhow_columns_test_cell(&data, place, "snippet").ptr == NULL);
}

static void knowhow_columns_test_fill_day_text(rows *builder, const void *subject) {
    const int32_t *day = subject;
    rows_begin(builder, 1);
    knowhow_columns_put_day(builder, 1, *day);
}

static void knowhow_columns_test_fill_time_text(rows *builder, const void *subject) {
    const int64_t *time_us = subject;
    rows_begin(builder, 1);
    knowhow_columns_put_time(builder, 1, *time_us);
}

static void knowhow_columns_test_day_and_time(ctest_t *test) {
    int32_t day = knowhow_columns_today(columns_base_us);
    rows_reply day_reply = {.fill = knowhow_columns_test_fill_day_text, .subject = &day};
    rows_reply time_reply = {.fill = knowhow_columns_test_fill_time_text, .subject = &columns_base_us};
    call_reply fixed = {0};
    char out_buf[64];
    core_buf_t buf;
    uint32_t bytes = rows_prepare(&day_reply, 1, &fixed);
    rows_fill_asked(&day_reply, &fixed, columns_tail);
    CHECK(test, core_buf_init(&buf, out_buf, sizeof out_buf));
    CHECK_EQ_I64(test, rows_render(columns_tail, bytes, &buf), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "2026-12-11");
    bytes = rows_prepare(&time_reply, 1, &fixed);
    rows_fill_asked(&time_reply, &fixed, columns_tail);
    CHECK(test, core_buf_init(&buf, out_buf, sizeof out_buf));
    CHECK_EQ_I64(test, rows_render(columns_tail, bytes, &buf), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "2026-12-11 16:40");
}

typedef struct knowhow_columns_test_pair {
    uint32_t first;
    uint32_t second;
} knowhow_columns_test_pair;

static uint32_t knowhow_columns_test_checks;

static bool knowhow_columns_test_pair_before(const void *context, uint32_t left, uint32_t right) {
    const knowhow_columns_test_pair *items = context;
    knowhow_columns_test_checks++;
    if (items[left].first != items[right].first) return items[left].first > items[right].first;
    return items[left].second > items[right].second;
}

static void knowhow_columns_test_pair_swap(void *context, uint32_t left, uint32_t right) {
    knowhow_columns_test_pair *items = context;
    knowhow_columns_test_pair held = items[left];
    items[left] = items[right];
    items[right] = held;
}

static knowhow_columns_test_pair columns_pairs[512];

static void knowhow_columns_test_tag_listed(ctest_t *test) {
    CHECK(test, knowhow_columns_tag_listed(core_str_from_cstr("bar,Cash,door"), core_str_from_cstr("cash")));
    CHECK(test, knowhow_columns_tag_listed(core_str_from_cstr("bar,Cash,door"), core_str_from_cstr("BAR")));
    CHECK(test, knowhow_columns_tag_listed(core_str_from_cstr("bar,Cash,door"), core_str_from_cstr("Door")));
    CHECK(test, !knowhow_columns_tag_listed(core_str_from_cstr("bar,Cash,door"), core_str_from_cstr("cas")));
    CHECK(test, !knowhow_columns_tag_listed(core_str_from_cstr("bar,Cash"), core_str_from_cstr("cashier")));
    CHECK(test, !knowhow_columns_tag_listed(core_str_from_cstr(""), core_str_from_cstr("bar")));
    CHECK(test, !knowhow_columns_tag_listed((core_str_t){NULL, 0}, core_str_from_cstr("bar")));
    CHECK(test, !knowhow_columns_tag_listed(core_str_from_cstr("bar"), (core_str_t){NULL, 0}));
}

static void knowhow_columns_test_sort_bound_and_ties(ctest_t *test) {
    knowhow_columns_order order = {.context = columns_pairs, .before = knowhow_columns_test_pair_before,
                                   .swap = knowhow_columns_test_pair_swap};
    knowhow_columns_test_checks = 0;
    knowhow_columns_sort(NULL, 4);
    knowhow_columns_sort(&order, 0);
    knowhow_columns_sort(&order, 1);
    CHECK_EQ_U64(test, knowhow_columns_test_checks, 0);
    for (uint32_t index = 0; index < 512u; index++) {
        columns_pairs[index] = (knowhow_columns_test_pair){.first = index / 2u, .second = index};
    }
    knowhow_columns_sort(&order, 512u);
    CHECK(test, knowhow_columns_test_checks > 0u && knowhow_columns_test_checks <= 10000u);
    for (uint32_t index = 0; index < 512u; index++) {
        CHECK_EQ_U64(test, columns_pairs[index].second, 511u - index);
    }
}

static void knowhow_columns_test_text_holds(ctest_t *test) {
    CHECK(test, knowhow_columns_text_holds(core_str_from_cstr("Hello"), false));
    CHECK(test, !knowhow_columns_text_holds(core_str_from_cstr("A\nB"), false));
    CHECK(test, knowhow_columns_text_holds(core_str_from_cstr("A\nB\tC"), true));
    CHECK(test, !knowhow_columns_text_holds(core_str_from_cstr("A\x01"), true));
    CHECK(test, !knowhow_columns_text_holds(core_str_from_cstr("A\x7F"), true));
    CHECK(test, !knowhow_columns_text_holds(core_str_from_cstr("\xFF"), true));
    CHECK(test, knowhow_columns_text_holds((core_str_t){NULL, 0}, false));
    CHECK(test, !knowhow_columns_text_holds((core_str_t){NULL, 1}, false));
}

CTEST_SUITE("knowhow_columns", {"table_meta", knowhow_columns_test_table_meta},
            {"all_flags_off", knowhow_columns_test_all_flags_off},
            {"flag_access_and_check", knowhow_columns_test_flag_access_and_check},
            {"flag_read", knowhow_columns_test_flag_read},
            {"flag_whom_each", knowhow_columns_test_flag_whom_each},
            {"flag_whom_all_and_editor", knowhow_columns_test_flag_whom_all_and_editor},
            {"title_missing_and_160_break", knowhow_columns_test_title_missing_and_160_break},
            {"tags_240_and_241", knowhow_columns_test_tags_240_and_241},
            {"stale_edges", knowhow_columns_test_stale_edges},
            {"snippet_positions", knowhow_columns_test_snippet_positions},
            {"snippet_cyrillic_borders", knowhow_columns_test_snippet_cyrillic_borders},
            {"null_and_no_text_hit", knowhow_columns_test_null_and_no_text_hit},
            {"day_and_time", knowhow_columns_test_day_and_time}, {"tag_listed", knowhow_columns_test_tag_listed},
            {"sort_bound_and_ties", knowhow_columns_test_sort_bound_and_ties},
            {"text_holds", knowhow_columns_test_text_holds})
