#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { SHAPE_OUTER = 1, SHAPE_ENTRY = 2, KEY_ID = 1, KEY_CHOSEN, KEY_TODAY, KEY_EMPTY, KEY_DAY, KEY_TEXT, KEY_TIME, KEY_STATE, KEY_TO };

static const rows_field calendar_columns[] = {
    {.name = "id", .shape = SHAPE_OUTER, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "chosen", .shape = SHAPE_OUTER, .key = KEY_CHOSEN, .kind = ROWS_COLUMN_WORDS},
    {.name = "today", .shape = SHAPE_OUTER, .key = KEY_TODAY, .kind = ROWS_COLUMN_WORDS},
    {.name = "empty_words", .shape = SHAPE_OUTER, .key = KEY_EMPTY, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = SHAPE_ENTRY, .key = KEY_ID, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "day", .shape = SHAPE_ENTRY, .key = KEY_DAY, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = SHAPE_ENTRY, .key = KEY_TEXT, .kind = ROWS_COLUMN_WORDS},
    {.name = "time", .shape = SHAPE_ENTRY, .key = KEY_TIME, .kind = ROWS_COLUMN_WORDS},
    {.name = "state", .shape = SHAPE_ENTRY, .key = KEY_STATE, .kind = ROWS_COLUMN_WORDS},
    {.name = "tone", .shape = SHAPE_ENTRY, .key = KEY_TO + 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = SHAPE_ENTRY, .key = KEY_TO, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Open"},
};
static const rows_list calendar_lists[] = {{.name = "entries", .shape = SHAPE_ENTRY, .parent = SHAPE_OUTER}};
static const rows_table calendar_table = {
    .columns = calendar_columns, .lists = calendar_lists, .shape = SHAPE_OUTER, .column_count = 11, .list_count = 1};

static const screendoc_read calendar_reads[] = {{.name = "club.month", .table = &calendar_table, .says = "chosen"}};
static const char *const calendar_links[] = {"staff"};
static const char *const calendar_press_takes[] = {"id"};
static const screendoc_press calendar_presses[] = {{.name = "club.pick", .takes = calendar_press_takes, .take_count = 1}};
static const screendoc_rules calendar_rules = {
    .reads = calendar_reads, .presses = calendar_presses, .links = calendar_links, .read_count = 1, .press_count = 1, .link_count = 1, .moves = true};

static const char calendar_good_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/month/rows\",\"componentId\":\"outer\"}},"
    "{\"id\":\"outer\",\"component\":\"Calendar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"value\":{\"@path\":\"chosen\"},\"today\":{\"@path\":\"today\"},\"emptyText\":{\"@path\":\"empty_words\"},"
    "\"children\":{\"path\":\"entries\",\"componentId\":\"entry\"}},"
    "{\"id\":\"entry\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"day\":{\"@path\":\"day\"},\"text\":{\"@path\":\"text\"},\"time\":{\"@path\":\"time\"},\"state\":{\"@path\":\"state\"},"
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}}";

static const char *calendar_judge(const char *parts) {
    return screendoc_kit_judged(&calendar_rules, screendoc_kit_small("\"month\":{\"read\":\"club.month\"}", parts), "today");
}

static const char *calendar_edit(const char *old_text, const char *fresh_text) {
    screendoc_kit_edit edit = {.old = old_text, .fresh = fresh_text};
    return calendar_judge(screendoc_kit_edited(calendar_good_parts, edit));
}

static void t_a_calendar_with_entries_passes_and_counts(ctest_t *test) {
    CHECK_EQ_STR(test, calendar_judge(calendar_good_parts), "");
    screendoc *doc = screendoc_kit_read();
    const screendoc_source *source = &doc->sources[0];
    CHECK(test, screendoc_shows_list(source, 0));
    CHECK(test, screendoc_shows_column(source, 1) && screendoc_shows_column(source, 2) && screendoc_shows_column(source, 3));
    CHECK(test, screendoc_shows_column(source, 5) && screendoc_shows_column(source, 6) && screendoc_shows_column(source, 10));
    static screendoc_feed feed;
    feed = screendoc_kit_feed("{\"month\":{\"rows\":[{\"entries\":[{\"text\":\"Alpha\"},{\"text\":\"Beta\"},{\"text\":\"Gamma\"}]}]}}");
    feed.rows[0] = 1;
    CHECK_EQ_U64(test, screendoc_drawn(doc, &feed), 5);
    CHECK_EQ_U64(test, screendoc_stored(doc, &feed), 28);
    CHECK_EQ_U64(test, screendoc_computed(doc, &feed), 0);
}

static void t_calendar_requires_form_catalog_and_needed_settings(ctest_t *test) {
    const char *no_catalog = calendar_edit("\"Calendar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",", "\"Calendar\",");
    CHECK(test, screendoc_kit_holds(no_catalog, "part outer: needs \"@catalogId\": io.github.simplesoftwareorg.jui.form.v1"));
    const char *no_today = calendar_edit(",\"today\":{\"@path\":\"today\"}", "");
    CHECK(test, screendoc_kit_holds(no_today, "part outer: needs \"today\"."));
    const char *no_empty = calendar_edit(",\"emptyText\":{\"@path\":\"empty_words\"}", "");
    CHECK(test, screendoc_kit_holds(no_empty, "part outer: needs \"emptyText\"."));
    const char *no_children = calendar_edit(",\"children\":{\"path\":\"entries\",\"componentId\":\"entry\"}", "");
    CHECK(test, screendoc_kit_holds(no_children, "part outer: needs \"children\"."));
    const char *no_action = calendar_edit(",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}", "");
    CHECK(test, screendoc_kit_holds(no_action, "part entry: needs \"action\"."));
}

static void t_calendar_children_and_entry_placement_are_closed(ctest_t *test) {
    const char *array_children = calendar_edit("\"children\":{\"path\":\"entries\",\"componentId\":\"entry\"}", "\"children\":[\"entry\"]");
    CHECK(test, screendoc_kit_holds(array_children, "must be {\"path\":\"...\",\"componentId\":\"...\"} of a list of CalendarEntry parts."));
    const char *wrong_child = calendar_edit("\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
                                            "\"day\":{\"@path\":\"day\"},\"text\":{\"@path\":\"text\"},\"time\":{\"@path\":\"time\"},"
                                            "\"state\":{\"@path\":\"state\"},\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}",
                                            "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}");
    CHECK(test, screendoc_kit_holds(wrong_child, "is not a CalendarEntry. Calendar.children only holds CalendarEntry parts."));
    const char *entry_outside =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/month/rows\",\"componentId\":\"outer\"}},"
        "{\"id\":\"outer\",\"component\":\"Column\",\"children\":{\"path\":\"entries\",\"componentId\":\"entry\"}},"
        "{\"id\":\"entry\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
        "\"day\":{\"@path\":\"day\"},\"text\":{\"@path\":\"text\"},"
        "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}}";
    CHECK(test, screendoc_kit_holds(calendar_judge(entry_outside), "is a CalendarEntry. A CalendarEntry stands only in the children of a Calendar."));
    const char *entry_root =
        "{\"id\":\"root\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
        "\"day\":\"2027-01-16\",\"text\":\"Night\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:staff\"}}}}";
    CHECK(test, screendoc_kit_holds(calendar_judge(entry_root), "stands only in the children of a Calendar, never as the root."));
}

static void t_the_days_are_signs_or_boxes(ctest_t *test) {
    CHECK_EQ_STR(test, calendar_edit("\"today\":", "\"days\":\"boxes\",\"today\":"), "");
    CHECK_EQ_STR(test, calendar_edit("\"today\":", "\"days\":\"signs\",\"today\":"), "");
    CHECK(test, screendoc_kit_holds(calendar_edit("\"today\":", "\"days\":\"rings\",\"today\":"), "part outer, days: "));
}

static void t_calendar_value_and_today_must_be_paths(ctest_t *test) {
    const char *literal_value = calendar_edit("\"value\":{\"@path\":\"chosen\"}", "\"value\":\"2027-01-16\"");
    CHECK(test, screendoc_kit_holds(literal_value, "part outer, value: must be a path to a column, {\"@path\":\"...\"}, never fixed text."));
    const char *literal_today = calendar_edit("\"today\":{\"@path\":\"today\"}", "\"today\":\"2027-01-16\"");
    CHECK(test, screendoc_kit_holds(literal_today, "part outer, today: must be a path to a column, {\"@path\":\"...\"}, never fixed text."));
}

static void t_calendar_entry_action_follows_button_go_rules(ctest_t *test) {
    const char *bad_to = calendar_edit("\"to\":{\"@path\":\"to\"}", "\"to\":{\"@path\":\"text\"}");
    CHECK(test, screendoc_kit_holds(bad_to, "is not a link of the row."));
    const char *literal_to = calendar_edit("\"to\":{\"@path\":\"to\"}", "\"to\":\"/night/2027-01-16\"");
    CHECK(test, screendoc_kit_holds(literal_to, "must come from the data, from a column that is a link."));
    const char *other_move = calendar_edit("\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}", "\"name\":\"_back\"");
    CHECK(test, screendoc_kit_holds(other_move, "only takes the action \"_go\" with a \"to\" link column."));
    const char *custom_press = calendar_edit("\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}",
                                             "\"name\":\"club.pick\",\"context\":{\"id\":{\"@path\":\"id\"}}");
    CHECK(test, screendoc_kit_holds(custom_press, "only takes the action \"_go\" with a \"to\" link column."));
}

static void t_calendar_entry_accepts_tone_path(ctest_t *test) {
    const char *with_tone = calendar_edit("\"state\":{\"@path\":\"state\"},",
                                          "\"state\":{\"@path\":\"state\"},\"juiTone\":{\"@path\":\"tone\"},");
    CHECK_EQ_STR(test, with_tone, "");
    CHECK(test, screendoc_shows_column(&screendoc_kit_read()->sources[0], 9));
}

static void t_calendar_refuses_unselected_settings(ctest_t *test) {
    CHECK_EQ_STR(test, calendar_judge(calendar_good_parts), "");
    CHECK(test, screendoc_kit_holds(calendar_edit("\"state\":{\"@path\":\"state\"},", "\"state\":{\"@path\":\"state\"},\"icon\":\"warning\","),
                                    "is not known here."));
    CHECK(test, screendoc_kit_holds(calendar_edit("\"value\":{\"@path\":\"chosen\"},", "\"value\":{\"@path\":\"chosen\"},\"min\":\"2027-01-01\","),
                                    "is not known here."));
}

CTEST_SUITE("screendoc_calendar",
            {"a_calendar_with_entries_passes_and_counts", t_a_calendar_with_entries_passes_and_counts},
            {"calendar_requires_form_catalog_and_needed_settings", t_calendar_requires_form_catalog_and_needed_settings},
            {"calendar_children_and_entry_placement_are_closed", t_calendar_children_and_entry_placement_are_closed},
            {"the_days_are_signs_or_boxes", t_the_days_are_signs_or_boxes},
            {"calendar_value_and_today_must_be_paths", t_calendar_value_and_today_must_be_paths},
            {"calendar_entry_action_follows_button_go_rules", t_calendar_entry_action_follows_button_go_rules},
            {"calendar_entry_accepts_tone_path", t_calendar_entry_accepts_tone_path},
            {"calendar_refuses_unselected_settings", t_calendar_refuses_unselected_settings})
