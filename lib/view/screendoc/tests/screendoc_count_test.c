#include "ctest/ctest.h"
#include "lib/view/screendoc/today_json.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char count_two[] = "{\"alerts\":{\"rows\":[{\"what\":\"The post waits\",\"kind\":\"late\"},{\"what\":\"No picture\",\"kind\":\"gap\"}],"
    "\"none\":[],\"may\":[{}]}}";
static const char count_source[] = "\"alerts\":{\"read\":\"desk.alerts\"}";
static const char count_one_row[] = "\"alerts\":{\"read\":\"desk.alerts\",\"rows\":1}";
static const char count_list[] = "\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"row\"}}";

static uint64_t screendoc_count_found(ctest_t *test, const char *parts) {
    uint64_t found[SCREENDOC_SOURCES_MAX];
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(count_source, parts), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(count_two);
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
    return found[0];
}

static const char *count_listed(const char *row) {
    return screendoc_kit_joined(screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",", count_list, ","), row, "");
}

static void t_an_alert_counts_only_as_plain_text_of_its_column(ctest_t *test) {
    CHECK_EQ_U64(test,
                 screendoc_count_found(test, count_listed("{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}")), 3);
    CHECK_EQ_U64(test,
                 screendoc_count_found(test, count_listed("{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"kind\"}}")), 0);
    CHECK_EQ_U64(test,
                 screendoc_count_found(test, count_listed("{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\","
        "\"args\":{\"value\":\"Solved: ${what}\"}}}")), 0);
    CHECK_EQ_U64(test, screendoc_count_found(test, count_listed("{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"},"
        "\"@accessibility\":{\"label\":\"All is well\"}}")), 0);
    CHECK_EQ_U64(test, screendoc_count_found(test, "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"All is well.\"}"), 0);
}

static void t_another_read_or_fewer_rows_show_fewer_alerts(ctest_t *test) {
    uint64_t found[SCREENDOC_SOURCES_MAX];
    CHECK_EQ_U64(test,
                 screendoc_count_found(test, count_listed("{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}")), 3);
    static screendoc_feed feed;
    feed = screendoc_kit_feed(count_two);
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("diary.upcoming"), found);
    CHECK_EQ_U64(test, found[0], 0);
    feed.rows[0] = 1;
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
    CHECK_EQ_U64(test, found[0], 1);
}

static const char *screendoc_count_after(const char *before, uint32_t count) {
    const char *names = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[", screendoc_kit_repeated("\"e#\",", count),
        "\"list\"]},");
    const char *list = screendoc_kit_joined("{\"id\":\"list\",\"component\":\"Column\",", count_list,
        ",{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}");
    const char *lines = screendoc_kit_repeated(screendoc_kit_joined("{\"id\":\"e#\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":", before, "},"),
                                               count);
    return screendoc_kit_joined(names, lines, list);
}

static void t_alerts_far_below_other_lines_do_not_count(ctest_t *test) {
    const char *twelve = "\"1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11\\n12\"";
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after("\"-\"", 22)), 3);
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after("\"-\"", 23)), 0);
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after(twelve, 1)), 3);
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after(twelve, 2)), 0);
    const char *built = screendoc_kit_joined("{\"@call\":\"formatString\",\"args\":{\"value\":", twelve, "}}");
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after(built, 2)), 0);
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after("\"abcdefghijabcdefghijabcdefghijabcdefghij\"", 22)), 3);
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after("\"abcdefghijabcdefghijabcdefghijabcdefghijk\"", 12)), 0);
}

static void t_letters_of_two_bytes_and_pictures_have_their_true_height(ctest_t *test) {
    const char *forty = screendoc_kit_joined("\"", screendoc_kit_repeated("\320\260", 40), "\"");
    CHECK_EQ_U64(test, screendoc_count_found(test, screendoc_count_after(forty, 22)), 3);
    const char *source = "\"alerts\":{\"read\":\"desk.alerts\"},\"waiting\":{\"read\":\"desk.waiting\"}";
    const char *shown = "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"posts\",\"list\"]},{\"id\":\"posts\",\"component\":\"Column\","
                        "\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Row\","
                        "\"children\":{\"path\":\"pictures\",\"componentId\":\"picture\"}},{\"id\":\"picture\",\"component\":\"Image\","
                        "\"url\":{\"@path\":\"picture\"},\"description\":{\"@path\":\"picture_words\"},\"fit\":\"contain\"},"
                        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"row\"}},"
                        "{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}";
    uint64_t found[SCREENDOC_SOURCES_MAX];
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(source, shown), "today"), "");
    for (uint32_t pictures = 2; pictures <= 3; pictures++) {
        const char *all = screendoc_kit_repeated("{\"picture\":\"/p\",\"picture_words\":\"A mask\"},", pictures - 1);
        const char *data = screendoc_kit_joined("{\"alerts\":{\"rows\":[{\"what\":\"Late\"}]},\"waiting\":{\"rows\":[{\"pictures\":[", all,
            "{\"picture\":\"/p\",\"picture_words\":\"A mask\"}]}]}}");
        static screendoc_feed feed;
        feed = screendoc_kit_feed(data);
        screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
        CHECK_EQ_U64(test, found[0], pictures == 2 ? 1 : 0);
    }
}

static void t_what_only_looks_like_an_alert_never_counts(ctest_t *test) {
    static const char data[] = "{\"alerts\":{\"rows\":[{\"what\":\"Late\",\"steps\":[{\"what\":\"Late\"}]}]}}";
    static const char *const rows[] = {
        "{\"id\":\"row\",\"component\":\"Icon\",\"text\":{\"@path\":\"what\"}}",
        "{\"id\":\"row\",\"component\":\"Column\",\"children\":{\"path\":\"steps\",\"componentId\":\"step\"}},"
        "{\"id\":\"step\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}"};
    uint64_t found[SCREENDOC_SOURCES_MAX];
    for (size_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        const char *said = screendoc_kit_reasons(screendoc_kit_small(count_source, count_listed(rows[index])), "today");
        CHECK(test, said[0] != '\0');
        static screendoc_feed feed;
        feed = screendoc_kit_feed(data);
        screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
        CHECK_EQ_U64(test, found[0], 0);
    }
}

static void t_yes_or_no_and_a_part_by_right_are_stored_too(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(count_source, count_listed("{\"id\":\"row\",\"component\":\"Text\","
        "\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}")), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed("{\"alerts\":{\"rows\":[{\"what\":true},{\"what\":false}]}}");
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), &feed), 2 * 4 + 2 * 5);
    const char *right = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/alerts/may\",\"componentId\":\"say\"}},"
                        "{\"id\":\"say\",\"component\":\"Text\",\"text\":\"12345\"}";
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(count_source, right), "today"), "");
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), NULL), 2 * 5);
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), NULL), 2);
}

static void t_lines_inside_the_row_push_its_alert_down(ctest_t *test) {
    const char *names = screendoc_kit_repeated("\"e#\",", 20);
    const char *row = screendoc_kit_joined("{\"id\":\"row\",\"component\":\"Column\",\"children\":[", names, "\"say\"]},");
    const char *lines = screendoc_kit_repeated("{\"id\":\"e#\",\"component\":\"Text\",\"text\":\"1\\n2\\n3\\n4\"},", 20);
    const char *rest = screendoc_kit_joined(row, lines, "{\"id\":\"say\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}");
    CHECK_EQ_U64(test, screendoc_count_found(test, count_listed(rest)), 0);
}

static void t_a_later_alert_counts_again_after_one_that_was_found(ctest_t *test) {
    const char *names = screendoc_kit_joined("{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"say\",", screendoc_kit_repeated("\"e#\",", 21),
        "\"end\"]},");
    const char *lines = screendoc_kit_repeated("{\"id\":\"e#\",\"component\":\"Divider\"},", 21);
    const char *more = screendoc_kit_joined(names, lines, "{\"id\":\"end\",\"component\":\"Divider\"},{\"id\":\"say\",\"component\":\"Text\","
        "\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}");
    CHECK_EQ_U64(test, screendoc_count_found(test, count_listed(more)), 3);
}

static void t_parts_are_counted_as_drawn(ctest_t *test) {
    const char *names = screendoc_kit_joined("{\"id\":\"row\",\"component\":\"Column\",\"children\":[", screendoc_kit_repeated("\"e#\",", 23), "\"end\"]},");
    const char *lines = screendoc_kit_repeated("{\"id\":\"e#\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}},", 23);
    const char *more = screendoc_kit_joined(names, lines, "{\"id\":\"end\",\"component\":\"Divider\"}");
    const char *rows = screendoc_kit_joined("{\"alerts\":{\"rows\":[", screendoc_kit_repeated("{\"what\":\"x\"},", 49), "{\"what\":\"y\"}]}}");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(count_source, count_listed(more)), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(rows);
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), &feed), 1 + 40 * 25);
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), &feed), 40 * 23 * 2);
    feed.rows[0] = 50;
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), &feed), 1 + 50 * 25);
    feed.rows[0] = 3;
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), &feed), 1 + 3 * 25);
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), NULL), 1);
}

static uint64_t count_looked(ctest_t *test, const char *parts, size_t drawn) {
    const char *rows = screendoc_kit_joined("{\"alerts\":{\"rows\":[", screendoc_kit_repeated("{\"what\":\"x\"},", 39), "{\"what\":\"y\"}]}}");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(count_one_row, parts), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(rows);
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), &feed), 1 + 40 * drawn);
    return screendoc_kit_read()->walk.looked;
}

static const char *count_icons(const char *name, uint32_t count) {
    const char *ids = screendoc_kit_repeated(screendoc_kit_joined("\"", name, "#\","), count - 1);
    const char *icon = screendoc_kit_joined("{\"id\":\"", name, "#\",\"component\":\"Icon\",\"name\":\"home\",\"weight\":1},");
    const char *icons = screendoc_kit_repeated(icon, count - 1);
    const char *last = screendoc_kit_joined("{\"id\":\"", name, "end\",\"component\":\"Icon\",\"name\":\"home\",\"weight\":1},");
    const char *head = screendoc_kit_joined("{\"id\":\"", name, "\",\"component\":\"Row\",\"children\":[");
    return screendoc_kit_joined(screendoc_kit_joined(head, ids, "\""), screendoc_kit_joined(name, "end\"]},", icons), last);
}

static void t_counting_the_widest_rows_looks_at_each_part_three_times(ctest_t *test) {
    static const char *const names[] = {"a", "b", "c", "d", "e", "f"};
    const char *parts = "";
    for (uint32_t index = 0; index < sizeof names / sizeof *names; index++) parts = screendoc_kit_joined(parts, count_icons(names[index], 24), "");
    const char *row = "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"c\",\"d\",\"e\",\"f\"]}";
    uint64_t looked = count_looked(test, count_listed(screendoc_kit_joined(parts, row, "")), 1 + 6 + 6 * 24);
    CHECK_EQ_U64(test, looked, 1 + 40 * (1 + 6 + 3 * 6 * 24));
}

static void t_counting_narrow_rows_looks_at_each_part_four_times_at_most(ctest_t *test) {
    const char *row = "{\"id\":\"row\",\"component\":\"Row\",\"children\":[\"say\",\"mark\"]},{\"id\":\"say\",\"component\":\"Text\","
                      "\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"home\"}";
    CHECK_EQ_U64(test, count_looked(test, count_listed(row), 3), 1 + 40 * (1 + 4 * 2));
}

static void t_counting_a_row_that_is_a_list_looks_at_each_part_once(ctest_t *test) {
    const char *root = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Row\",", count_list, ",");
    CHECK_EQ_U64(test, count_looked(test, screendoc_kit_joined(root, "{\"id\":\"row\",\"component\":\"Icon\",\"name\":\"home\"}", ""), 1), 1 + 40);
}

static void t_the_store_counts_a_word_twice_and_on_a_button_three_times(ctest_t *test) {
    const char *parts = "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"t\",\"b\"]},{\"id\":\"t\",\"component\":\"Text\",\"text\":\"12345\"},"
                        "{\"id\":\"b\",\"component\":\"Button\",\"child\":\"w\",\"action\":{\"event\":{\"name\":\"screens.open\","
                            "\"context\":{\"screen\":\"week\"}}},"
                        "\"@accessibility\":{\"label\":\"1234567\",\"description\":\"12\"}},{\"id\":\"w\",\"component\":\"Text\",\"text\":\"1234\"}";
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("", parts), "today"), "");
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), NULL), 2 * 5 + 7 + 2 + 3 * 4);
}

static void t_the_design_s_first_screen_is_counted_with_its_rows(ctest_t *test) {
    static const char data[] =
        "{\"alerts\":{\"rows\":[{\"what\":\"Late\",\"why\":\"No\",\"steps\":[{\"words\":\"Do\",\"step\":1}]}],\"none\":[],\"may\":[{}]},"
        "\"waiting\":{\"rows\":[{\"title\":\"One\",\"pictures\":[{\"picture\":\"/p\",\"picture_words\":\"A mask\"}],\"look\":[{\"words\":\"Look\","
            "\"words_long\":\"Look at One\"}]}],"
        "\"none\":[],\"may\":[{}]},\"shifts\":{\"rows\":[],\"none\":[{\"text\":\"Free\"}],\"may\":[{}]},\"nights\":{\"rows\":[{\"title\":\"N\","
            "\"day_words\":\"Fri\"}],\"none\":[],\"may\":[{}]}}";
    uint64_t found[SCREENDOC_SOURCES_MAX];
    CHECK_EQ_STR(test, screendoc_kit_reasons((const char *)today_json, "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(data);
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), &feed), 50);
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), &feed), 171);
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
    CHECK_EQ_U64(test, found[0], 1);
    CHECK_EQ_U64(test, found[1], 0);
}

CTEST_SUITE("screendoc_count", {"an_alert_counts_only_as_plain_text_of_its_column", t_an_alert_counts_only_as_plain_text_of_its_column},
            {"another_read_or_fewer_rows_show_fewer_alerts", t_another_read_or_fewer_rows_show_fewer_alerts},
            {"alerts_far_below_other_lines_do_not_count", t_alerts_far_below_other_lines_do_not_count},
            {"lines_inside_the_row_push_its_alert_down", t_lines_inside_the_row_push_its_alert_down},
            {"a_later_alert_counts_again_after_one_that_was_found", t_a_later_alert_counts_again_after_one_that_was_found},
            {"letters_of_two_bytes_and_pictures_have_their_true_height", t_letters_of_two_bytes_and_pictures_have_their_true_height},
            {"what_only_looks_like_an_alert_never_counts", t_what_only_looks_like_an_alert_never_counts},
            {"yes_or_no_and_a_part_by_right_are_stored_too", t_yes_or_no_and_a_part_by_right_are_stored_too},
            {"parts_are_counted_as_drawn", t_parts_are_counted_as_drawn},
            {"counting_the_widest_rows_looks_at_each_part_three_times", t_counting_the_widest_rows_looks_at_each_part_three_times},
            {"counting_narrow_rows_looks_at_each_part_four_times_at_most", t_counting_narrow_rows_looks_at_each_part_four_times_at_most},
            {"counting_a_row_that_is_a_list_looks_at_each_part_once", t_counting_a_row_that_is_a_list_looks_at_each_part_once},
            {"the_store_counts_a_word_twice_and_on_a_button_three_times", t_the_store_counts_a_word_twice_and_on_a_button_three_times},
            {"the_design_s_first_screen_is_counted_with_its_rows", t_the_design_s_first_screen_is_counted_with_its_rows})
