#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenchart/tests/screenchart_kit.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { ROW_BYTES = 8192, PARTS_BYTES = 1024 };

static const char bars_alone[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/told/rows\",\"componentId\":\"bars\"}},"
    "{\"id\":\"bars\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"@accessibility\":{\"label\":\"Per day\"},"
    "\"rows\":{\"path\":\"days\"},\"label\":{\"@path\":\"day\"},\"unknown\":\"not known\",\"weight\":2,\"children\":[\"one\"]},"
    "{\"id\":\"one\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Amount\",\"value\":<}";
static const char days_of_three[] = "{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":812,\"slow_ms_count\":1900},{\"day\":\"2026-12-25\","
                                    "\"asked_count\":0,\"slow_ms_count\":0},{\"day\":\"2026-12-26\",\"asked_count\":null,\"slow_ms_count\":null}],"
                                    "\"parts\":[{\"part\":\"own\",\"share_count\":61},{\"part\":\"disk\",\"share_count\":39}]}";

static const char whole_days[] = "{\"days\":[{\"day\":\"2026-12-24\",\"spent_count\":812,\"known\":true},{\"day\":\"2026-12-25\",\"spent_count\":55,"
                                 "\"known\":false},{\"day\":\"2026-12-26\",\"spent_count\":55}]}";

static bool drawn(const char *row, const char *said) {
    return strstr(screenchart_kit_row(row, false), said) != NULL;
}

static bool one_value(const char *value) {
    static char parts[PARTS_BYTES];
    const char *place = strchr(bars_alone, '<');
    int written = snprintf(parts, sizeof parts, "%.*s%s%s", (int)(place - bars_alone), bars_alone, value, place + 1);
    return written > 0 && (size_t)written < sizeof parts && strcmp(screendoc_chart_kit_judged(parts), "") == 0;
}

static bool whole_value(const char *known) {
    static char value[PARTS_BYTES];
    int written = snprintf(value, sizeof value, "{\"@path\":\"spent_count\"}%s", known);
    return written > 0 && (size_t)written < sizeof value && one_value(value);
}

static void t_a_chart_becomes_a_picture_and_a_text_under_it(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK_EQ_STR(test, screenchart_kit_parts("bars", false),
                 ",{\"id\":\"b1__bars\",\"component\":\"Column\",\"children\":[\"b1__bars__drawn\",\"b1__bars__said\"]}"
                 ",{\"id\":\"b1__bars__said\",\"component\":\"Column\",\"children\":{\"path\":\"_t__bars\",\"componentId\":\"_state\"}}"
                 ",{\"id\":\"b1__bars__drawn\",\"component\":\"Column\",\"children\":{\"path\":\"_c__bars\",\"componentId\":\"b1__bars__chart\"}}"
                 ",{\"id\":\"b1__bars__chart\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
                 "\"labels\":{\"@path\":\"_labels\"},\"@accessibility\":{\"label\":{\"@path\":\"_told\"}},\"decimals\":0,"
                 "\"children\":[\"b1__asked\",\"b1__slow\"]}");
    CHECK_EQ_STR(test, screenchart_kit_parts("asked", false),
                 ",{\"id\":\"b1__asked\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
                 "\"label\":\"Requests\",\"color\":\"blue\",\"values\":{\"@path\":\"asked\"},"
                 "\"unknown\":{\"@path\":\"_u__asked\"},\"unknownLabel\":\"not known\"}");
    CHECK(test, strstr(screenchart_kit_parts("slow", false), "\"label\":\"Slow ones (ms)\",\"values\":{\"@path\":\"slow\"},"
                                                         "\"unknown\":{\"@path\":\"_u__slow\"}") != NULL);
    CHECK(test, strstr(screenchart_kit_parts("pie", false), "\"decimals\":0,\"values\":{\"@path\":\"_values\"},"
                                                                 "\"unknown\":{\"@path\":\"_unknown\"},\"unknownLabel\":\"unknown\"}") != NULL);
    CHECK_EQ_STR(test, screenchart_kit_parts("card", false), "no chart");
}

static void t_a_row_gives_its_lists_and_the_same_as_text(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK_EQ_STR(test, screenchart_kit_row(days_of_three, false),
                 "{,\"_c__bars\":[{\"_labels\":[\"Thu\",\"Fri\",\"Sat\"],\"asked\":[812,0,0],\"_u__asked\":[0,0,1],"
                 "\"slow\":[1900,0,0],\"_u__slow\":[0,0,1],"
                 "\"_told\":\"Requests per day. Thu 24 Dec: Requests 812, Slow ones 1,900\u00a0ms; Fri 25 Dec: Requests 0, Slow ones 0\u00a0ms; "
                 "Sat 26 Dec: Requests not known, Slow ones not known.\"}],\"_t__bars\":[{\"text\":\"Sat: not known\"}],"
                 "\"_c__pie\":[{\"_labels\":[\"Own work 61\u00a0%\",\"Disk 39\u00a0%\"],\"_values\":[61,39],\"_unknown\":[],"
                 "\"_told\":\"Where the time goes. Own work: 61\u00a0%; Disk: 39\u00a0%.\"}],\"_t__pie\":[]}");
    CHECK(test, screenchart_kit_out()->spoken > 100 && screenchart_kit_out()->drawn == 8);
}

static void t_an_unknown_part_of_a_day_is_named_and_not_drawn_as_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":812},{\"day\":\"2026-12-25\",\"asked_count\":1,\"slow_ms_count\":2}]}",
                      "\"_labels\":[\"Thu\",\"Fri\"],\"asked\":[812,1],\"_u__asked\":[],\"slow\":[0,2],\"_u__slow\":[1],"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":812},{\"day\":\"2026-12-25\",\"asked_count\":1,\"slow_ms_count\":2}]}",
                      "\"_t__bars\":[{\"text\":\"Thu (Slow ones): not known\"}]"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\"},{\"day\":\"2026-12-25\"}]}",
                      "\"_c__bars\":[],\"_t__bars\":[{\"text\":\"Thu 24 Dec: Requests not known"));
    CHECK(test, drawn("{}", "\"_c__bars\":[],\"_t__bars\":[{\"text\":\"not known\"}],\"_c__pie\":[],\"_t__pie\":[{\"text\":\"unknown\"}]"));
}

static void t_a_pie_names_an_unknown_part_and_a_loss_is_text(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK(test, drawn("{\"parts\":[{\"part\":\"own\",\"share_count\":61},{\"part\":\"disk\"}]}",
                      "\"_c__pie\":[{\"_labels\":[\"Own work 61\u00a0%\",\"Disk\"],\"_values\":[61,0],\"_unknown\":[0,1],\"_told\":\"Where the time goes. "
                      "Own work: 61\u00a0%; Disk: unknown.\"}],\"_t__pie\":[{\"text\":\"Disk: unknown\"}]"));
    CHECK(test, drawn("{\"parts\":[{\"part\":\"own\",\"share_count\":0},{\"part\":\"disk\"}]}", "\"_c__pie\":[],"));
    CHECK(test, drawn("{\"parts\":[{\"part\":\"own\",\"share_count\":61},{\"part\":\"new\",\"share_count\":-3}]}",
                      "\"_c__pie\":[],\"_t__pie\":[{\"text\":\"Own work: 61\u00a0%; Else: \u22123\u00a0%\"}]"));
    CHECK(test, drawn("{\"parts\":[{\"part\":\"own\",\"share_count\":0}]}", "\"_c__pie\":[],\"_t__pie\":[{\"text\":\"Own work: 0\u00a0%\"}]"));
}

static const char *many_rows(const char *list, const char *each, uint32_t count) {
    static char row[ROW_BYTES];
    core_buf_t text;
    CORE_BUF_START(&text, row);
    core_buf_put_str(&text, core_str_from_cstr(list));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&text, core_str_from_cstr(index == 0 ? each + 1 : each));
    core_buf_put_str(&text, core_str_from_cstr("]}"));
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

static void t_31_points_and_8_parts_are_the_most(ctest_t *test) {
    static const char day[] = ",{\"day\":\"2026-12-24\",\"asked_count\":5,\"slow_ms_count\":6}";
    static const char part[] = ",{\"part\":\"own\",\"share_count\":1}";
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK(test, drawn(many_rows("{\"days\":[", day, 31), "\"_labels\":[\"24 Dec\",\"24 Dec\""));
    CHECK(test, drawn(many_rows("{\"days\":[", day, 32), "\"_c__bars\":[],\"_t__bars\":[{\"text\":\"Too many for one chart: 32, at most 31.\"}]"));
    CHECK(test, drawn(many_rows("{\"parts\":[", part, 8), "\"_values\":[1,1,1,1,1,1,1,1]"));
    CHECK(test, drawn(many_rows("{\"parts\":[", part, 9), "Too many for one chart: 9, at most 8."));
    CHECK(test, drawn(many_rows("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":5,\"slow_ms_count\":6},", ",{\"day\":\"2026-12-25\"}", 9),
                      "\"_t__bars\":[{\"text\":\"25 Dec, 25 Dec, 25 Dec, 25 Dec, 25 Dec, 25 Dec and 3 more: not known\"}]"));
}

static void t_a_page_without_charts_tells_every_number(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    CHECK_EQ_STR(test, screenchart_kit_parts("pie", true),
                 ",{\"id\":\"b1__pie\",\"component\":\"Column\",\"children\":[\"b1__pie__said\"]}"
                 ",{\"id\":\"b1__pie__said\",\"component\":\"Column\",\"children\":{\"path\":\"_t__pie\",\"componentId\":\"_state\"}}");
    CHECK_EQ_STR(test, screenchart_kit_parts("asked", true), "");
    CHECK_EQ_STR(test, screenchart_kit_row("{\"parts\":[{\"part\":\"own\",\"share_count\":61}]}", true),
                 "{,\"_t__bars\":[{\"text\":\"not known\"}],\"_t__pie\":[{\"text\":\"Own work: 61\u00a0%\"}]}");
}

static void t_money_stays_cents_and_a_loss_is_a_bar_below(ctest_t *test) {
    CHECK(test, one_value("{\"@path\":\"taken_cents\"}"));
    CHECK(test, strstr(screenchart_kit_parts("bars", false), "\"component\":\"Column\"") != NULL);
    CHECK(test, strstr(screenchart_kit_parts("bars", false), ",{\"id\":\"b1__bars\",\"weight\":2,") != NULL);
    CHECK(test, strstr(screenchart_kit_parts("bars", false), "\"decimals\":2,") != NULL);
    CHECK(test, strstr(screenchart_kit_parts("one", false), "\"label\":\"Amount (\u20ac)\"") != NULL);
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"taken_cents\":123456},{\"day\":\"2026-12-25\",\"taken_cents\":-5}]}",
                      "\"one\":[123456,-5],\"_u__one\":[],\"_told\":\"Per day. Thu 24 Dec: 1,234.56\u00a0\u20ac; Fri 25 Dec: \u22120.05\u00a0\u20ac.\""));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"taken_cents\":1073741824}]}",
                      "\"_c__bars\":[],\"_t__bars\":[{\"text\":\"Thu 24 Dec: 10,737,418.24"));
}

static void t_a_divided_number_is_rounded_once(ctest_t *test) {
    CHECK(test, one_value("{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"asked_count\"},\"b\":1000000,\"decimals\":1}}"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":56050000},{\"day\":\"2026-12-25\",\"asked_count\":56049999}]}",
                      "\"one\":[561,560],\"_u__one\":[],\"_told\":\"Per day. Thu 24 Dec: 56.1; Fri 25 Dec: 56.0.\""));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":-50000}]}", "\"one\":[-1],"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":9000000000000000000}]}", "\"_t__bars\":[{\"text\":\"Thu 24 Dec: too large\"}]"));
}

static void t_a_number_that_is_known_is_not_called_unknown(ctest_t *test) {
    CHECK(test, one_value("{\"@path\":\"asked_count\"}"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":1000000000000001},{\"day\":\"2026-12-25\"}]}",
                      "\"_c__bars\":[],\"_t__bars\":[{\"text\":\"Thu 24 Dec: too large; Fri 25 Dec: not known\"}]"));
}

static void t_a_point_that_is_not_whole_is_not_known(ctest_t *test) {
    CHECK(test, whole_value(",\"known\":{\"@path\":\"known\"}"));
    CHECK(test, drawn(whole_days, "\"one\":[812,0,0],\"_u__one\":[0,1,1],"
                                 "\"_told\":\"Per day. Thu 24 Dec: 812; Fri 25 Dec: not known; Sat 26 Dec: not known.\""));
    CHECK(test, strstr(screenchart_kit_row(whole_days, false), "55") == NULL && strstr(screenchart_kit_row(whole_days, true), "55") == NULL);
}

static void t_days_have_names_that_differ(ctest_t *test) {
    CHECK(test, one_value("{\"@path\":\"asked_count\"}"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-12\",\"asked_count\":1},{\"day\":\"2026-12-19\",\"asked_count\":2},{\"day\":\"2026-12-26\"}]}",
                      "\"_labels\":[\"12 Dec\",\"19 Dec\",\"26 Dec\"]"));
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-20\",\"asked_count\":1},{\"day\":\"2026-12-26\",\"asked_count\":2}]}", "\"_labels\":[\"Sun\",\"Sat\"]"));
    screenchart_kit_today("2027-01-04");
    CHECK(test, drawn("{\"days\":[{\"day\":\"2026-12-20\",\"asked_count\":1},{\"day\":\"2027-01-02\",\"asked_count\":2}]}",
                      "\"_labels\":[\"20 Dec 2026\",\"2 Jan\"]"));
    screenchart_kit_today("");
}

static void t_a_closed_column_leaves_without_a_trace(ctest_t *test) {
    static const char days[] = "{\"days\":[{\"day\":\"2026-12-24\",\"asked_count\":812},{\"day\":\"2026-12-25\",\"asked_count\":5}]}";
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_chart_kit_parts), "");
    screenchart_kit_closed(1u << 2);
    CHECK(test, strstr(screenchart_kit_parts("bars", false), "\"children\":[\"b1__asked\"]") != NULL);
    CHECK_EQ_STR(test, screenchart_kit_parts("slow", false), "");
    CHECK(test, drawn(days, "\"asked\":[812,5],\"_u__asked\":[],\"_told\":\"Requests per day. Thu 24 Dec: 812; Fri 25 Dec: 5.\"}],\"_t__bars\":[]"));
    CHECK(test, !drawn(days, "low") && strstr(screenchart_kit_row(days, true), "\"_t__bars\":[{\"text\":\"Thu 24 Dec: 812; Fri 25 Dec: 5\"}]") != NULL);
    screenchart_kit_closed(1u << 1);
    CHECK(test, strstr(screenchart_kit_parts("bars", false), "BarChart") == NULL);
    CHECK_EQ_STR(test, screenchart_kit_row(days, false), "{,\"_t__bars\":[],\"_t__pie\":[]}");
    screenchart_kit_closed(0);
}

static void t_a_long_name_is_cut(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_chart_kit_judged(screendoc_kit_edited(screendoc_chart_kit_parts, (screendoc_kit_edit){.old = "\"label\":{\"@path\":\"day\"}",
        .fresh = "\"label\":{\"@path\":\"old\"}"})), "");
    CHECK(test, drawn("{\"days\":[{\"old\":\"Twenty four bytes of name\",\"asked_count\":1,\"slow_ms_count\":1},{\"old\":\"Twenty and four of these\"}]}",
                      "\"_labels\":[\"Twenty four bytes of \u2026\",\"Twenty and four of these\"]"));
    CHECK(test, drawn("{\"days\":[{\"old\":\"Twenty letters here \u00e9\u00e9\u00e9\u00e9\",\"asked_count\":1}]}",
                      "\"_labels\":[\"Twenty letters here \u2026\"]"));
}

CTEST_SUITE("screenchart", {"a_chart_becomes_a_picture_and_a_text_under_it", t_a_chart_becomes_a_picture_and_a_text_under_it},
            {"a_row_gives_its_lists_and_the_same_as_text", t_a_row_gives_its_lists_and_the_same_as_text},
            {"an_unknown_part_of_a_day_is_named_and_not_drawn_as_nothing", t_an_unknown_part_of_a_day_is_named_and_not_drawn_as_nothing},
            {"a_pie_names_an_unknown_part_and_a_loss_is_text", t_a_pie_names_an_unknown_part_and_a_loss_is_text},
            {"31_points_and_8_parts_are_the_most", t_31_points_and_8_parts_are_the_most},
            {"a_page_without_charts_tells_every_number", t_a_page_without_charts_tells_every_number},
            {"money_stays_cents_and_a_loss_is_a_bar_below", t_money_stays_cents_and_a_loss_is_a_bar_below},
            {"a_divided_number_is_rounded_once", t_a_divided_number_is_rounded_once},
            {"a_number_that_is_known_is_not_called_unknown", t_a_number_that_is_known_is_not_called_unknown},
            {"a_point_that_is_not_whole_is_not_known", t_a_point_that_is_not_whole_is_not_known},
            {"days_have_names_that_differ", t_days_have_names_that_differ},
            {"a_closed_column_leaves_without_a_trace", t_a_closed_column_leaves_without_a_trace},
            {"a_long_name_is_cut", t_a_long_name_is_cut})
