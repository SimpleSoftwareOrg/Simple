#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

enum { TEXT_TEST_TAIL = 4096, TEXT_TEST_OUT = 4096 };

static unsigned char text_test_tail[TEXT_TEST_TAIL];
static char text_test_out[TEXT_TEST_OUT];

static const char *knowhow_columns_text_render(rows_fill_fn fill, const void *subject) {
    rows_reply reply = {.fill = fill, .subject = subject};
    call_reply fixed = {0};
    core_buf_t buffer;
    uint32_t bytes = rows_prepare(&reply, 1, &fixed);
    if (fixed.overflow != 0u || bytes > sizeof text_test_tail) return "overflow";
    rows_fill_asked(&reply, &fixed, text_test_tail);
    if (!core_buf_init(&buffer, text_test_out, sizeof text_test_out)) return "nobuf";
    if (rows_render(text_test_tail, bytes, &buffer) != ROWS_RENDERED) return "bad";
    return core_buf_cstr(&buffer);
}

static void knowhow_columns_text_fill_head(rows *builder, const void *subject) {
    knowhow_columns_put_head_line(builder, subject);
}

static void knowhow_columns_text_fill_tags(rows *builder, const void *subject) {
    const core_str_t *tags = subject;
    knowhow_columns_put_tags_line(builder, *tags);
}

static void knowhow_columns_text_fill_steps(rows *builder, const void *subject) {
    const core_str_t *steps = subject;
    knowhow_columns_put_steps(builder, *steps);
}

static void knowhow_columns_text_fill_body(rows *builder, const void *subject) {
    knowhow_columns_put_body_page(builder, subject);
}

static void knowhow_columns_text_fill_checked(rows *builder, const void *subject) {
    knowhow_columns_put_checked(builder, subject);
}

static void knowhow_columns_text_fill_own_read(rows *builder, const void *subject) {
    const uint32_t *flags = subject;
    knowhow_columns_put_own_read(builder, flags[0] != 0u, flags[1] != 0u, flags[2]);
}

static void knowhow_columns_text_fill_snippet(rows *builder, const void *subject) {
    const core_str_t *pair = subject;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    knowhow_columns_put_snippet_line(builder, pair[0], pair[1]);
}

static void knowhow_columns_text_fill_search_head(rows *builder, const void *subject) {
    const core_str_t *needle = subject;
    knowhow_columns_put_search_head(builder, *needle, 3);
}

static void knowhow_columns_text_head_and_tags(ctest_t *test) {
    knowhow_columns_head head = {.title = core_str_from_cstr("Open\tbar"), .editor_name = core_str_from_cstr("Olga"),
                                 .time_us = 1797000000000000, .article = 12, .version = 2, .latest = 3, .editor = 1,
                                 .category = 4, .owners_only = 1, .restored = 1};
    core_str_t tags = core_str_from_cstr("bar,cash");
    core_str_t empty = {NULL, 0};
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_head, &head),
                 "Article 12: Open bar\nVersion 2 of 3, 2026-12-11 16:40 by Olga; category 4; owners only; "
                 "restores an earlier version\n");
    head.owners_only = 0;
    head.restored = 0;
    head.editor_name = empty;
    head.editor = 99;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_head, &head),
                 "Article 12: Open bar\nVersion 2 of 3, 2026-12-11 16:40 by person 99; category 4; staff\n");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_tags, &tags), "Tags: bar,cash\n");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_tags, &empty), "");
}

static void knowhow_columns_text_steps_and_start(ctest_t *test) {
    core_str_t steps = core_str_from_cstr("First\nSecond\nThird");
    core_str_t empty = {NULL, 0};
    core_str_t cyr = core_str_from_cstr("\xd0\x96\xd0\xb8");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_steps, &steps),
                 "Steps:\n1. First\n2. Second\n3. Third\n");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_steps, &empty), "");
    CHECK_EQ_U64(test, knowhow_columns_letter_start(cyr, 0), 0);
    CHECK_EQ_U64(test, knowhow_columns_letter_start(cyr, 1), 2);
    CHECK_EQ_U64(test, knowhow_columns_letter_start(cyr, 2), 2);
    CHECK_EQ_U64(test, knowhow_columns_letter_start(cyr, 4), 4);
    CHECK_EQ_U64(test, knowhow_columns_letter_start(empty, 3), 0);
}

static void knowhow_columns_text_body_page(ctest_t *test) {
    knowhow_columns_body_page page = {.body = core_str_from_cstr("Hello world"), .article = 7, .version = 2, .offset = 0,
                                      .room = 100};
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_body, &page), "\nHello world\n");
    page.room = 5;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_body, &page),
                 "\nHello\n\nMore: the body has 11 bytes; ask get_knowhow_article with article 7, version 2 and offset 5.\n");
    page.offset = 6;
    page.room = 100;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_body, &page), "\nworld\n");
    page.offset = 11;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_body, &page), "");
    page.body = (core_str_t){"\xd0\x96\xd0\xb8", 4};
    page.offset = 0;
    page.room = 3;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_body, &page),
                 "\n\xd0\x96\n\nMore: the body has 4 bytes; ask get_knowhow_article with article 7, version 2 and offset 2.\n");
}

static void knowhow_columns_text_checked_and_read(ctest_t *test) {
    int32_t day = knowhow_columns_today(1797000000000000);
    knowhow_columns_checked checked = {.checker_name = core_str_from_cstr("Olga"), .created_us = 1797000000000000,
                                       .checker = 1, .checked_version = 2, .checked_day = 0, .today = day};
    uint32_t flags[3] = {0, 0, 4};
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_checked, &checked), "");
    checked.today = day + 180;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_checked, &checked),
                 "Never checked; stale: not checked for 180 days or more.\n");
    checked.checked_day = day;
    checked.today = day + 179;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_checked, &checked),
                 "Checked 2026-12-11 by Olga at version 2.\n");
    checked.today = day + 180;
    checked.checker_name = (core_str_t){NULL, 0};
    checked.checker = 44;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_checked, &checked),
                 "Checked 2026-12-11 by person 44 at version 2; stale: not checked for 180 days or more.\n");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_own_read, flags), "");
    flags[1] = 1;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_own_read, flags),
                 "You have not marked version 4 read; mark_knowhow_read records it.\n");
    flags[0] = 1;
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_own_read, flags), "You marked version 4 read.\n");
}

static void knowhow_columns_text_snippet_and_search_head(ctest_t *test) {
    core_str_t pair[2] = {core_str_from_cstr("Count the till."), core_str_from_cstr("till")};
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_snippet, pair), "   Count the till.\n");
    CHECK_EQ_STR(test, knowhow_columns_text_render(knowhow_columns_text_fill_search_head, &pair[1]),
                 "Articles with \"till\": 3 (title hits first, then the most hits)\n");
    knowhow_columns_put_name(NULL, pair[1], 1);
    knowhow_columns_put_head_line(NULL, NULL);
    knowhow_columns_put_tags_line(NULL, pair[1]);
    knowhow_columns_put_steps(NULL, pair[1]);
    knowhow_columns_put_body_page(NULL, NULL);
    knowhow_columns_put_checked(NULL, NULL);
    knowhow_columns_put_own_read(NULL, true, true, 1);
    knowhow_columns_put_snippet_line(NULL, pair[0], pair[1]);
    knowhow_columns_put_search_head(NULL, pair[1], 1);
}

static const rows_field row_test_fields[] = {
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "id"},
    {.name = "to_article", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "to_article", .thing = "article"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "title"},
    {.name = "tags", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TAGS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "tags"},
    {.name = "more_tags", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_FACT_MORE_TAGS, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "more_tags"},
    {.name = "changed_day", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_CHANGED, .kind = ROWS_COLUMN_DAY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "changed_day"},
    {.name = "version_number", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_VERSION, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "version_number"},
    {.name = "owners_only", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_FACT_OWNERS_ONLY, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "owners_only"},
    {.name = "to_read", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_FACT_TO_READ, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "to_read"},
    {.name = "to_read_count", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_FACT_TO_READ_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "to_read_count"},
    {.name = "other_year", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_FACT_OTHER_YEAR, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "other_year"},
};

static const rows_table row_test_table = {.columns = row_test_fields,
                                          .shape = KNOWHOW_COLUMNS_SHAPE_PAGE,
                                          .column_count = sizeof row_test_fields / sizeof row_test_fields[0]};

static void knowhow_columns_text_fill_page_row(rows *builder, const void *subject) {
    knowhow_columns_put_page_row(builder, subject);
}

static bool knowhow_columns_text_tags_are(const char *tags, const char *want, const char *more) {
    knowhow_columns_article item = {.article = 1, .version = 1, .has_text = 1, .changed_day = 1, .tags = core_str_from_cstr(tags)};
    rows_reply reply = {.fill = knowhow_columns_text_fill_page_row, .subject = &item};
    rows_data data;
    rows_place place = {0};
    rows_place unnamed = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t bytes = 0;
    if (!rows_collect(&reply, text_test_tail, sizeof text_test_tail, &bytes)) return false;
    if (!rows_data_open(&data, text_test_tail, bytes, &row_test_table) || rows_data_unnamed(&data, &unnamed)) return false;
    if (!rows_data_next(&data, &place)) return false;
    core_str_t said = rows_data_text(&data, place, core_str_from_cstr("tags"), digits);
    if (want == NULL ? said.ptr != NULL : !core_str_eq(said, core_str_from_cstr(want))) return false;
    said = rows_data_text(&data, place, core_str_from_cstr("more_tags"), digits);
    return more == NULL ? said.ptr == NULL : core_str_eq(said, core_str_from_cstr(more));
}

static void t_the_tags_of_a_page_are_whole_tags(ctest_t *test) {
    static const char tag[] = "forty letters stand in this one tag here";
    static char many[400];
    static char whole[400];
    size_t used = 0;
    CHECK(test, knowhow_columns_text_tags_are("", NULL, NULL));
    CHECK(test, knowhow_columns_text_tags_are(" , ,", NULL, "0"));
    CHECK(test, knowhow_columns_text_tags_are("bar,  evening ,cash", "bar, evening, cash", "0"));
    CHECK(test, knowhow_columns_text_tags_are("\xD0\xB1\xD0\xB0\xD1\x80, \xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80",
                                              "\xD0\xB1\xD0\xB0\xD1\x80, \xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80", "0"));
    for (uint32_t index = 0; index < 7u; index++) used += (size_t)snprintf(many + used, sizeof many - used, index == 0u ? "%s" : ", %s", tag);
    (void)snprintf(whole, sizeof whole, "%s, %s, %s, %s, %s", tag, tag, tag, tag, tag);
    CHECK(test, strlen(whole) <= KNOWHOW_COLUMNS_TAGS_SHOWN && knowhow_columns_text_tags_are(many, whole, "1"));
    CHECK(test, knowhow_columns_text_tags_are(whole, whole, "0"));
}

CTEST_SUITE("knowhow_columns_text", {"head_and_tags", knowhow_columns_text_head_and_tags},
            {"steps_and_start", knowhow_columns_text_steps_and_start},
            {"body_page", knowhow_columns_text_body_page},
            {"checked_and_read", knowhow_columns_text_checked_and_read},
            {"snippet_and_search_head", knowhow_columns_text_snippet_and_search_head},
            {"the_tags_of_a_page_are_whole_tags", t_the_tags_of_a_page_are_whole_tags})
