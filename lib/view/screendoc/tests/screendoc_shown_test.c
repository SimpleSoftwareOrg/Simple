#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screendoc/today_json.h"

enum { SHOWN_COLUMNS = 0, SHOWN_LISTS, SHOWN_WIDE = 257, SHOWN_MANY = 65, SHOWN_NAME_BYTES = 8, SHOWN_KEYS = 200 };

static char shown_said[1024];
static char shown_names[SHOWN_WIDE][SHOWN_NAME_BYTES];
static rows_field shown_fields[SHOWN_WIDE];
static rows_list shown_lists[SHOWN_MANY];

static void shown_put(core_buf_t *text, const char *name) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_char(text, ' ');
}

static const char *shown_of(uint32_t place, uint32_t which) {
    const screendoc_source *source = &screendoc_kit_read()->sources[place];
    const rows_table *table = source->read->table;
    core_buf_t text;
    (void)core_buf_init(&text, shown_said, sizeof shown_said);
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (which == SHOWN_COLUMNS && screendoc_shows_column(source, index)) shown_put(&text, table->columns[index].name);
    }
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (which == SHOWN_LISTS && screendoc_shows_list(source, index)) shown_put(&text, table->lists[index].name);
    }
    return shown_said;
}

static void t_a_whole_screen_tells_which_columns_it_shows(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_reasons((const char *)today_json, "today"), "");
    CHECK_EQ_STR(test, shown_of(0, SHOWN_COLUMNS), "what why words step ");
    CHECK_EQ_STR(test, shown_of(0, SHOWN_LISTS), "steps ");
    CHECK_EQ_STR(test, shown_of(1, SHOWN_COLUMNS),
                 "channel_name title beginning goes_out picture picture_words text words words_long post content_hash text ");
    CHECK_EQ_STR(test, shown_of(1, SHOWN_LISTS), "pictures picture_note look needs ");
    CHECK_EQ_STR(test, shown_of(2, SHOWN_COLUMNS), "title day_words time_words position ");
    CHECK_EQ_STR(test, shown_of(3, SHOWN_COLUMNS), "title day_words ");
}

static const char *shown_small(const char *sources, const char *parts) {
    return screendoc_kit_reasons(screendoc_kit_small(sources, parts), "today");
}

static void t_titles_and_labels_show_their_columns_too(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/a/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Descriptions\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"title\":{\"@path\":\"title\"},"
        "\"children\":[\"item\"]},"
        "{\"id\":\"item\",\"component\":\"DescriptionItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"label\":{\"@path\":"
        "\"day_words\"},\"child\":\"text\"},"
        "{\"id\":\"text\",\"component\":\"Text\",\"text\":\"x\",\"@accessibility\":{\"description\":{\"@path\":\"position\"}}}";
    CHECK_EQ_STR(test, shown_small("\"a\":{\"read\":\"rota.mine\"}", parts), "");
    CHECK_EQ_STR(test, shown_of(0, SHOWN_COLUMNS), "title day_words position ");
}

static void t_two_sources_of_one_read_do_not_share_their_columns(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"one\",\"two\"]},"
        "{\"id\":\"one\",\"component\":\"Column\",\"children\":{\"path\":\"/a/rows\",\"componentId\":\"one_t\"}},"
        "{\"id\":\"one_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
        "{\"id\":\"two\",\"component\":\"Column\",\"children\":{\"path\":\"/b/rows\",\"componentId\":\"two_t\"}},"
        "{\"id\":\"two_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"}}";
    CHECK_EQ_STR(test, shown_small("\"a\":{\"read\":\"desk.week\"},\"b\":{\"read\":\"desk.week\"}", parts), "");
    CHECK_EQ_STR(test, shown_of(0, SHOWN_COLUMNS), "title ");
    CHECK_EQ_STR(test, shown_of(1, SHOWN_COLUMNS), "day_words ");
    CHECK_EQ_STR(test, shown_of(0, SHOWN_LISTS), "");
}

static bool shown_table_sound(uint16_t columns, uint16_t lists) {
    const rows_table table = {.columns = shown_fields, .lists = shown_lists, .shape = 1, .column_count = columns, .list_count = lists};
    const screendoc_read read = {.name = "wide.read", .table = &table, .says = "c0"};
    const screendoc_rules rules = {.reads = &read, .read_count = 1};
    return rows_table_sound(&table) && screendoc_rules_sound(&rules);
}

static void shown_fill(void) {
    core_buf_t name;
    for (uint32_t index = 0; index < SHOWN_WIDE; index++) {
        (void)core_buf_init(&name, shown_names[index], SHOWN_NAME_BYTES);
        core_buf_put_char(&name, 'c');
        core_buf_put_u64(&name, index);
        shown_fields[index] = (rows_field){.name = shown_names[index], .shape = (index / SHOWN_KEYS + 1) & UINT16_MAX,
                                           .key = (index % SHOWN_KEYS) & UINT8_MAX, .kind = ROWS_COLUMN_WORDS};
    }
    for (uint32_t index = 0; index < SHOWN_MANY; index++) {
        shown_lists[index] = (rows_list){.name = shown_names[SHOWN_KEYS + index % (SHOWN_WIDE - SHOWN_KEYS)], .shape = (index + 2) & UINT16_MAX, .parent = 1};
    }
}

static void t_a_table_has_at_most_256_columns_and_64_lists(ctest_t *test) {
    shown_fill();
    for (uint32_t index = SHOWN_WIDE - SHOWN_KEYS; index < SHOWN_MANY; index++) shown_lists[index].parent = 3;
    CHECK(test, shown_table_sound(256, 64));
    CHECK(test, !shown_table_sound(257, 64));
    CHECK(test, !shown_table_sound(256, 65));
    CHECK(test, rows_table_sound(&(rows_table){.columns = shown_fields, .lists = shown_lists, .shape = 1, .column_count = 257, .list_count = 65}));
}

static void t_past_the_last_mark_nothing_counts_as_shown(ctest_t *test) {
    screendoc_source source = {0};
    for (uint32_t index = 0; index < 4; index++) source.shown.columns[index] = UINT64_MAX;
    source.shown.lists = UINT64_MAX;
    CHECK(test, screendoc_shows_column(&source, 255) && !screendoc_shows_column(&source, 256));
    CHECK(test, screendoc_shows_list(&source, 63) && !screendoc_shows_list(&source, 64));
}

CTEST_SUITE("screendoc_shown", {"a_whole_screen_tells_which_columns_it_shows", t_a_whole_screen_tells_which_columns_it_shows},
            {"titles_and_labels_show_their_columns_too", t_titles_and_labels_show_their_columns_too},
            {"two_sources_of_one_read_do_not_share_their_columns", t_two_sources_of_one_read_do_not_share_their_columns},
            {"a_table_has_at_most_256_columns_and_64_lists", t_a_table_has_at_most_256_columns_and_64_lists},
            {"past_the_last_mark_nothing_counts_as_shown", t_past_the_last_mark_nothing_counts_as_shown})
