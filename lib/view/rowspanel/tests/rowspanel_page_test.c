#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rowspanel/tests/rowspanel_kit.h"
#include "lib/view/rowspanel/tests/rowspanel_sample.h"

static core_str_t page_words(const char *words) {
    return core_str_from_cstr(words);
}

static void page_show(ctest_t *test, const char *layout) {
    CHECK_EQ_I64(test, rowspanel_kit_show(layout), A2UI_VIEW_OK);
}

static void t_a_closed_panel_costs_no_component(ctest_t *test) {
    (void)rowspanel_kit_begin();
    page_show(test, "tabs(note)");
    CHECK_EQ_U64(test, rowspanel_kit_components("runsC"), 0);
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 0);
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"), "none");
    page_show(test, "tabs(note,runs)");
    CHECK_EQ_U64(test, rowspanel_kit_components("runsC"), 7);
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 7);
}

static void t_a_line_has_the_sentence_and_the_count(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->form = ROWSPANEL_LINE;
    page_show(test, "tabs(runs)");
    CHECK_EQ_U64(test, rowspanel_kit_components("runsC"), 2);
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 1);
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_Body", "@catalogId"), "\"io.github.simplesoftwareorg.jui.work.v1\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_Body", "title"), "\"All are well\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_Body", "spoken"), "\"Runs: All are well\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_Body", "count"), "3");
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"), "none");
}

static void t_a_list_has_actions(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_Body", "children"), "[\"runsC_head\",\"runsC_body\",\"runsC_more\"]");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "children"), "{\"path\":\"/runsC/rows\",\"componentId\":\"runsC_row\"}");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_row", "action"),
                 "{\"event\":{\"name\":\"run.open\",\"context\":{\"row\":{\"@path\":\"key\"}}}}");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_more", "children"), "{\"path\":\"/runsC/more\",\"componentId\":\"runsC_more_row\"}");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_more_row", "action"), "{\"event\":{\"name\":\"run.all\"}}");
    list->open = page_words("");
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_row", "action"), "none");
}

static void t_a_table_has_the_columns_named(ctest_t *test) {
    static const rowspanel_column columns[] = {
        {.title = {.ptr = "Runs", .len = 4}, .field = ROWSPANEL_COUNT},
        {.title = {.ptr = "Name", .len = 4}, .field = ROWSPANEL_TITLE},
    };
    rowspanel_list *list = rowspanel_kit_begin();
    list->form = ROWSPANEL_TABLE;
    list->columns = columns;
    list->column_count = 2;
    list->open = page_words("");
    page_show(test, "tabs(runs)");
    CHECK_EQ_U64(test, rowspanel_kit_components("runsC"), 8);
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 6);
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "rows"), "{\"@path\":\"/runsC/rows\"}");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "sort"), "{\"@path\":\"/runsC/sort\"}");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "rowKey"), "\"key\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "emptyText"), "\"All are well\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "children"), "[\"runsC_c0\",\"runsC_c1\"]");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c0", "field"), "\"count\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c0", "type"), "\"number\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c1", "title"), "\"Name\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c1", "type"), "\"text\"");
}

static void t_a_row_says_what_it_has(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->row_count = 1;
    *rowspanel_kit_row(0) = (rowspanel_row){
        .key = page_words("k0"), .title = page_words("Paint the fence"), .note = page_words("Two coats"), .label = page_words("At work"),
        .time = page_words("4 min"), .count = 3, .share = 1200, .due = 500, .state = ROWSPANEL_RUNS, .has = 7,
    };
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"),
                 "[{\"key\":\"k0\",\"sign\":\"item\",\"tone\":\"accent\",\"title\":\"Paint the fence\",\"note\":\"Two coats\","
                 "\"label\":\"At work\",\"time\":\"4 min\",\"count\":3,\"value\":1000,\"due\":500}]");
    *rowspanel_kit_row(0) = (rowspanel_row){.key = page_words("k0"), .count = 3, .share = 7, .due = 5, .has = ROWSPANEL_HAS_DUE};
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"), "[{\"key\":\"k0\",\"sign\":\"item\",\"title\":\"k0\"}]");
}

static void t_long_and_unreadable_texts_are_made_fit(ctest_t *test) {
    static const char *const cases[][2] = {
        {"a\nb\x7f" "c", "\"title\":\"a b c\""},
        {"a\xff" "b", "\"title\":\"a?b\""},
        {"a\xe2\x80\xae" "b", "\"title\":\"a?b\""},
        {"\xe2\x9d\xa4\xef\xb8\x8f", "\"title\":\"\xe2\x9d\xa4\xef\xb8\x8f\""},
        {"say \"yes\"", "\"title\":\"say \\\"yes\\\"\""},
    };
    static char long_text[97];
    rowspanel_list *list = rowspanel_kit_begin();
    list->row_count = 1;
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        rowspanel_kit_row(0)->title = page_words(cases[index][0]);
        page_show(test, "tabs(runs)");
        CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), cases[index][1]) != NULL);
    }
    memset(long_text, 'x', sizeof long_text);
    rowspanel_kit_row(0)->title = (core_str_t){.ptr = long_text, .len = 96};
    page_show(test, "tabs(runs)");
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "xxxx\"") != NULL);
    rowspanel_kit_row(0)->title.len = 97;
    page_show(test, "tabs(runs)");
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "xxxx\xe2\x80\xa6\"") != NULL);
}

static void t_the_sample_shows_six_lists(ctest_t *test) {
    static const rowspanel_form forms[] = {ROWSPANEL_LINE, ROWSPANEL_LIST, ROWSPANEL_TABLE};
    static const uint32_t parts[] = {2, 7, 9};
    static rowspanel_sample sample = {.now = ROWSPANEL_SAMPLE_HEARD};
    for (size_t index = 0; index < sizeof forms / sizeof *forms; index++) {
        sample.form = forms[index];
        rowspanel_kit_table(rowspanel_sample_rows, ROWSPANEL_SAMPLE_LISTS, &sample);
        page_show(test, "row(500:tabs(machines,accounts,runs),500:tabs(alarms,queue,folders))");
        CHECK_EQ_U64(test, rowspanel_kit_components("machinesC"), parts[index]);
        CHECK_EQ_U64(test, rowspanel_kit_components("foldersC"), parts[index]);
        CHECK(test, strlen(rowspanel_kit_sent()) < 32768);
    }
}

static void t_what_runs_has_a_word(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    rowspanel_kit_row(0)->state = ROWSPANEL_RUNS;
    list->words[ROWSPANEL_RUNS] = page_words("");
    CHECK_EQ_I64(test, rowspanel_kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    rowspanel_kit_row(0)->label = page_words("At work");
    page_show(test, "tabs(runs)");
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "\"tone\":\"accent\",\"title\":\"k0\",\"label\":\"At work\"") != NULL);
}

static void page_refused(ctest_t *test, const rowspanel_list *changed) {
    rowspanel_list *list = rowspanel_kit_begin();
    *list = *changed;
    CHECK_EQ_I64(test, rowspanel_kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
}

static void t_a_list_that_is_not_sound_is_refused(ctest_t *test) {
    rowspanel_list list = *rowspanel_kit_begin();
    list.total = 2;
    page_refused(test, &list);
    list.total = 3;
    list.more = page_words("more");
    page_refused(test, &list);
    list.more = page_words("# of # more");
    page_refused(test, &list);
    list.more = page_words("# more");
    list.all = page_words("");
    page_refused(test, &list);
    list.all = page_words("run.all");
    list.open = page_words("run open");
    page_refused(test, &list);
    list.open = page_words("run.open");
    list.unknown = page_words("");
    page_refused(test, &list);
    list.unknown = page_words("No news");
    list.form = ROWSPANEL_TABLE;
    page_refused(test, &list);
    list.open = page_words("");
    page_refused(test, &list);
}

static void t_table_column_titles_are_cleaned(ctest_t *test) {
    static char long_title[100];
    rowspanel_column columns[] = {
        {.title = page_words("\xff"), .field = ROWSPANEL_TITLE},
        {.title = page_words("a\xe2\x80\xae" "b\nc"), .field = ROWSPANEL_NOTE},
        {.title = {.ptr = long_title, .len = sizeof long_title}, .field = ROWSPANEL_LABEL},
    };
    rowspanel_list *list = rowspanel_kit_begin();
    memset(long_title, 'x', sizeof long_title);
    list->form = ROWSPANEL_TABLE;
    list->columns = columns;
    list->column_count = 3;
    list->open = page_words("");
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c0", "title"), "\"?\"");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_c1", "title"), "\"a?b c\"");
    CHECK_EQ_U64(test, strlen(rowspanel_kit_prop("runsC_c2", "title")), ROWSPANEL_TITLE_MAX + 2);
    CHECK(test, strstr(rowspanel_kit_prop("runsC_c2", "title"), "xxxx\xe2\x80\xa6\"") != NULL);
}

static void t_table_empty_text_when_no_rows_shown(ctest_t *test) {
    static const rowspanel_column columns[] = {
        {.title = {.ptr = "Name", .len = 4}, .field = ROWSPANEL_TITLE},
    };
    rowspanel_list *list = rowspanel_kit_begin();
    list->form = ROWSPANEL_TABLE;
    list->columns = columns;
    list->column_count = 1;
    list->open = page_words("");
    list->row_count = 0;
    list->rows = NULL;
    list->total = 5;
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"), "[]");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "emptyText"), "\"Nothing runs\"");
    list->news.now = 9000;
    page_show(test, "tabs(runs)");
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_body", "emptyText"), "\"No news since 14:02\"");
}

static void t_a_row_without_a_good_key_is_refused(ctest_t *test) {
    static const char *const keys[] = {"", "two words", "a\"b", "12345678901234567890123456789012345678901234567890123456789012345"};
    rowspanel_list *list;
    for (size_t index = 0; index < sizeof keys / sizeof *keys; index++) {
        (void)rowspanel_kit_begin();
        rowspanel_kit_row(2)->key = page_words(keys[index]);
        CHECK_EQ_I64(test, rowspanel_kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    }
    list = rowspanel_kit_begin();
    list->row_count = 50;
    list->total = 50;
    rowspanel_kit_row(49)->key = page_words("k0");
    CHECK_EQ_I64(test, rowspanel_kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
}

CTEST_SUITE("rowspanel_page",
            {"a_closed_panel_costs_no_component", t_a_closed_panel_costs_no_component},
            {"a_line_has_the_sentence_and_the_count", t_a_line_has_the_sentence_and_the_count},
            {"a_list_has_actions", t_a_list_has_actions},
            {"a_table_has_the_columns_named", t_a_table_has_the_columns_named},
            {"table_column_titles_are_cleaned", t_table_column_titles_are_cleaned},
            {"table_empty_text_when_no_rows_shown", t_table_empty_text_when_no_rows_shown},
            {"a_row_says_what_it_has", t_a_row_says_what_it_has},
            {"long_and_unreadable_texts_are_made_fit", t_long_and_unreadable_texts_are_made_fit},
            {"the_sample_shows_six_lists", t_the_sample_shows_six_lists},
            {"what_runs_has_a_word", t_what_runs_has_a_word},
            {"a_list_that_is_not_sound_is_refused", t_a_list_that_is_not_sound_is_refused},
            {"a_row_without_a_good_key_is_refused", t_a_row_without_a_good_key_is_refused})
