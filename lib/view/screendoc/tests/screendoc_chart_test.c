#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static bool chart_says(const char *old_text, const char *fresh_text, const char *said) {
    return screendoc_kit_holds(screendoc_chart_kit_judged(screendoc_kit_edited(screendoc_chart_kit_parts, (screendoc_kit_edit){.old = old_text,
        .fresh = fresh_text})), said);
}

static void t_bars_and_a_pie_pass_and_mark_what_they_show(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    const screendoc_source *source = &screendoc_kit_read()->sources[0];
    CHECK(test, screendoc_shows_list(source, 0) && screendoc_shows_list(source, 1));
    CHECK(test, screendoc_shows_column(source, 2) && screendoc_shows_column(source, 4) && screendoc_shows_column(source, 5));
    CHECK(test, screendoc_shows_column(source, 8) && screendoc_shows_column(source, 9));
    CHECK(test, !screendoc_shows_column(source, 6) && !screendoc_shows_column(source, 1));
}

static void t_a_chart_stands_in_the_row_that_has_the_list(ctest_t *test) {
    CHECK(test, chart_says("\"rows\":{\"path\":\"days\"}", "\"rows\":{\"path\":\"weeks\"}", "part bars, rows: "));
    CHECK(test, chart_says("\"rows\":{\"path\":\"days\"}", "\"rows\":{\"path\":\"total_count\"}", "needs the path of a list. This path is a single value."));
    CHECK(test, chart_says("\"rows\":{\"path\":\"days\"},", "", "part bars: needs \"rows\"."));
    CHECK(test, chart_says("{\"path\":\"/told/rows\",\"componentId\":\"card\"}", "[\"card\"]", "Put the chart into the part that is drawn for each row"));
}

static void t_a_chart_has_its_title_and_the_word_for_not_known(ctest_t *test) {
    CHECK(test, chart_says("\"@accessibility\":{\"label\":\"Requests per day\"},", "", "part bars: needs \"@accessibility\":{\"label\":\"...\"}"));
    CHECK(test, chart_says("\"unknown\":\"not known\",", "", "part bars: needs \"unknown\"."));
    CHECK(test, chart_says("\"unknown\":\"not known\"", "\"unknown\":\"\"", "part bars: needs words in \"unknown\""));
    CHECK(test, chart_says("\"unknown\":\"not known\"", "\"unknown\":{\"@path\":\"day\"}", "part bars, unknown: "));
}

static void t_a_point_is_named_by_a_day_or_by_written_words(ctest_t *test) {
    CHECK(test, chart_says("\"label\":{\"@path\":\"day\"}", "\"label\":{\"@path\":\"day_state\"}", "A state gets its words with juiPick."));
    CHECK(test, chart_says("\"label\":{\"@path\":\"day\"}", "\"label\":{\"@path\":\"asked_count\"}", "names each point: a day or words of the row."));
    CHECK(test, chart_says("\"label\":{\"@path\":\"day\"}", "\"label\":{\"@call\":\"upper\","
        "\"args\":{\"value\":{\"@path\":\"day\"}}}", "The server writes a day itself"));
    CHECK(test, chart_says("\"own\":\"Own work\"", "\"own\":{\"@path\":\"share_count\"}", "The server writes a day itself"));
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_kit_edited(screendoc_chart_kit_parts, (screendoc_kit_edit){.old = "\"label\":{\"@path\":\"day\"}",
                                                                                      .fresh = "\"label\":{\"@path\":\"old\"}"})), "");
}

static void t_an_amount_is_a_number_or_money_of_the_row(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_kit_edited(screendoc_chart_kit_parts, (screendoc_kit_edit){.old = "{\"@path\":\"share_count\"}",
        .fresh = "{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"share_count\"},\"b\":10,\"decimals\":1}}"})), "");
    CHECK(test, chart_says("{\"@path\":\"share_count\"}", "{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"share_count\"},"
        "\"b\":0}}", "a written whole b"));
    CHECK(test, chart_says("{\"@path\":\"share_count\"}", "{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"share_count\"},"
        "\"b\":10,\"decimals\":4}}", "at most 3 decimals"));
    CHECK(test, chart_says("{\"@path\":\"share_count\"}", "{\"@path\":\"part\"}", "is a number or money of the row"));
    CHECK(test, chart_says("{\"@path\":\"share_count\"}", "{\"@path\":\"total_count\"}", "part pie, value: "));
    CHECK(test, chart_says("{\"@path\":\"share_count\"}", "61", "part pie, value: "));
}

static void t_series_of_one_chart_are_of_one_kind(ctest_t *test) {
    CHECK(test, chart_says("\"value\":{\"@path\":\"slow_ms_count\"}", "\"value\":{\"@path\":\"taken_cents\"}", "is of another kind than the first Series"));
    CHECK(test, chart_says("\"value\":{\"@path\":\"slow_ms_count\"}", "\"value\":{\"@path\":\"taken_cents\"}", "The server writes \u20ac."));
    CHECK(test, chart_says("\"value\":{\"@path\":\"slow_ms_count\"}",
                           "\"value\":{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"slow_ms_count\"},"
                           "\"b\":1000,\"decimals\":1}}", "all have the same decimals"));
    CHECK(test, chart_says("\"unit\":\"ms\"", "\"unit\":\"milliseconds\"", "part slow, unit: is at most 8 bytes"));
}

static void t_series_stand_in_bars_and_nowhere_else(ctest_t *test) {
    CHECK(test, chart_says("\"children\":[\"bars\",\"pie\"]", "\"children\":[\"bars\",\"pie\",\"slow\"]", "slow"));
    CHECK(test, chart_says("\"id\":\"slow\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Slow ones\","
                           "\"unit\":\"ms\",\"value\":{\"@path\":\"slow_ms_count\"}", "\"id\":\"slow\",\"component\":\"Text\",\"text\":\"Slow ones\"",
                           "BarChart.children only holds Series parts."));
    CHECK(test, chart_says("\"children\":[\"asked\",\"slow\"]", "\"children\":[]", "is a written list of 1 to 5 ids of Series parts."));
    CHECK(test, chart_says("\"children\":[\"asked\",\"slow\"]", "\"children\":{\"path\":\"days\","
        "\"componentId\":\"slow\"}", "is a written list of 1 to 5 ids"));
    CHECK(test, screendoc_kit_holds(screendoc_chart_kit_judged("{\"id\":\"root\",\"component\":\"Series\","
        "\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"a\",\"value\":{\"@path\":\"b\"}}"),
                                    "stands only in the children of a BarChart, never as the root."));
}

static void t_what_the_server_writes_is_refused(ctest_t *test) {
    CHECK(test, chart_says("\"color\":\"blue\"", "\"values\":[1,2]", "is not known here."));
    CHECK(test, chart_says("\"color\":\"blue\"", "\"color\":\"#ff0000\"", "part asked, color: "));
    CHECK(test, chart_says("\"rows\":{\"path\":\"days\"}", "\"rows\":{\"path\":\"days\"},\"height\":300", "is not known here."));
}

static void t_six_charts_are_the_most(ctest_t *test) {
    static const char pie[] = "{\"id\":\"p#\",\"component\":\"PieChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
        "\"@accessibility\":{\"label\":\"Parts\"},\"rows\":{\"path\":\"parts\"},"
                              "\"label\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"part\"},\"from\":{\"own\":\"Own\"},"
                              "\"otherwise\":\"Else\"}},\"unknown\":\"unknown\",\"value\":{\"@path\":\"share_count\"}},";
    static const char frame[] = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/told/rows\",\"componentId\":\"card\"}},"
                                "{\"id\":\"card\",\"component\":\"Column\",\"children\":[\"p0\",\"p1\",\"p2\",\"p3\",\"p4\",\"p5\"";
    const char *six = screendoc_chart_kit_judged(screendoc_kit_joined(screendoc_kit_repeated(pie, 6), frame, "]}"));
    CHECK_EQ_STR(test, six, "");
    CHECK(test, screendoc_kit_holds(screendoc_chart_kit_judged(screendoc_kit_joined(screendoc_kit_repeated(pie, 7), frame, ",\"p6\"]}")),
        "hold more than 6 charts."));
}

static bool many_says(uint32_t charts, uint32_t series, const char *label, const char *said) {
    return screendoc_kit_holds(screendoc_chart_kit_judged(screendoc_chart_kit_many(charts, series, label)), said);
}

static void t_a_block_with_charts_fits_a_page_by_itself(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_many(4, 1, "Requests")), "");
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_many(2, 2, "Disk")), "");
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_many(1, 5, "Own work")), "");
    CHECK(test, many_says(5, 1, "Requests", "hold charts with more than 372 values ") && many_says(2, 4, "Disk", "hold charts with more than 372 values "));
    CHECK(test, many_says(2, 2, "Requests of all people", "take more than 5200 bytes to tell"));
}

static void t_the_rows_that_always_show_count_each(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_listed(screendoc_chart_kit_many(1, 1, "Requests")), "");
    CHECK(test, screendoc_kit_holds(screendoc_chart_kit_listed(screendoc_chart_kit_many(2, 1, "Requests")), "say in \"rows\" of the source that it is one."));
}

static const char *many_edited(uint32_t charts, uint32_t series, screendoc_kit_edit edit) {
    return screendoc_chart_kit_judged(screendoc_chart_kit_everywhere(screendoc_chart_kit_many(charts, series, "Requests"), edit));
}

static void t_what_can_be_long_is_counted(ctest_t *test) {
    static const char forty[] = "\"unknown\":\"nobody has written it down on that day\"";
    const screendoc_kit_edit words = {.old = "\"unknown\":\"not known\"", .fresh = forty};
    const screendoc_kit_edit money = {.old = "asked_count", .fresh = "taken_cents"};
    const screendoc_kit_edit names = {.old = "\"@path\":\"day\"", .fresh = "\"@path\":\"old\""};
    CHECK_EQ_STR(test, many_edited(1, 1, words), "");
    CHECK(test, screendoc_kit_holds(many_edited(1, 5, words), "take more than 5200 bytes to tell"));
    CHECK_EQ_STR(test, many_edited(4, 1, money), "");
    CHECK(test, screendoc_kit_holds(many_edited(1, 5, money), "take more than 5200 bytes to tell"));
    CHECK_EQ_STR(test, many_edited(3, 1, names), "");
    CHECK(test, screendoc_kit_holds(many_edited(4, 1, names), "take more than 5200 bytes to tell"));
}

static const char *whole_said(const char *fresh) {
    return screendoc_chart_kit_judged(screendoc_kit_edited(screendoc_chart_kit_parts, (screendoc_kit_edit){.old = "\"value\":{\"@path\":\"asked_count\"}",
        .fresh = fresh}));
}

static void t_a_value_that_is_not_always_whole_names_its_state(ctest_t *test) {
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"spent_count\"}"), "Name in \"known\" of this part: known"));
    CHECK_EQ_STR(test, whole_said("\"value\":{\"@path\":\"spent_count\"},\"known\":{\"@path\":\"known\"}"), "");
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"spent_count\"},\"known\":{\"@path\":\"estimated\"}"),
                                    "names the fact beside the value"));
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"spent_count\"},\"known\":true"), "part asked, known: "));
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"asked_count\"},\"known\":{\"@path\":\"known\"}"), "names the fact beside the value"));
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"rough_count\"}"), "so a chart cannot show this value yet."));
    CHECK(test, screendoc_kit_holds(whole_said("\"value\":{\"@path\":\"rough_count\"},\"known\":{\"@path\":\"estimated\"}"),
                                    "cannot be shown in a chart yet."));
}

CTEST_SUITE("screendoc_chart", {"bars_and_a_pie_pass_and_mark_what_they_show", t_bars_and_a_pie_pass_and_mark_what_they_show},
            {"a_chart_stands_in_the_row_that_has_the_list", t_a_chart_stands_in_the_row_that_has_the_list},
            {"a_chart_has_its_title_and_the_word_for_not_known", t_a_chart_has_its_title_and_the_word_for_not_known},
            {"a_point_is_named_by_a_day_or_by_written_words", t_a_point_is_named_by_a_day_or_by_written_words},
            {"an_amount_is_a_number_or_money_of_the_row", t_an_amount_is_a_number_or_money_of_the_row},
            {"series_of_one_chart_are_of_one_kind", t_series_of_one_chart_are_of_one_kind},
            {"series_stand_in_bars_and_nowhere_else", t_series_stand_in_bars_and_nowhere_else},
            {"what_the_server_writes_is_refused", t_what_the_server_writes_is_refused},
            {"six_charts_are_the_most", t_six_charts_are_the_most},
            {"a_block_with_charts_fits_a_page_by_itself", t_a_block_with_charts_fits_a_page_by_itself},
            {"the_rows_that_always_show_count_each", t_the_rows_that_always_show_count_each},
            {"what_can_be_long_is_counted", t_what_can_be_long_is_counted},
            {"a_value_that_is_not_always_whole_names_its_state", t_a_value_that_is_not_always_whole_names_its_state})
