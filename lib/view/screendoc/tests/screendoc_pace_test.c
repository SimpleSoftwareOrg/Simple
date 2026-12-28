#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char pace_sources[] = "\"pace\":{\"read\":\"desk.pace\"}";

static const char pace_good[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/pace/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Column\",\"children\":[\"name\",\"bar\"]},"
    "{\"id\":\"name\",\"component\":\"Text\",\"text\":{\"@path\":\"title\"},\"juiVerbatim\":true},"
    "{\"id\":\"bar\",\"component\":\"PaceBar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.work.v1\",\"label\":\"\","
    "\"value\":{\"@path\":\"used\"},\"tone\":\"accent\",\"weight\":2}";

static const char pace_data[] = "{\"pace\":{\"rows\":[{\"title\":\"Tips\",\"used\":500}],\"none\":[],\"may\":[]}}";

static const char *pace_said(const char *parts) {
    return screendoc_kit_judged(&screendoc_kit_pace_rules, screendoc_kit_small(pace_sources, parts), "today");
}

static const char *pace_with(const char *old, const char *fresh) {
    return pace_said(screendoc_kit_edited(pace_good, (screendoc_kit_edit){old, fresh}));
}

static void t_a_bar_in_a_list_is_a_screen(ctest_t *test) {
    CHECK(test, screendoc_rules_sound(&screendoc_kit_pace_rules));
    CHECK_EQ_STR(test, pace_said(pace_good), "");
    CHECK_EQ_STR(test, pace_with("\"value\":{\"@path\":\"used\"},", ""), "");
    CHECK_EQ_STR(test, pace_with("\"label\":\"\"", "\"label\":\"Used\""), "");
}

static void t_a_share_comes_only_from_a_share_column(ctest_t *test) {
    static const char *const unbound = "part bar, value: a share comes only from the data: {\"@path\":\"...\"} inside a list whose rows have a share.\n";
    static const char *const forms[] = {"500", "[500]", "\"500\"", "{\"@call\":\"formatString\",\"args\":{\"value\":\"${used}\"}}"};
    for (size_t index = 0; index < sizeof forms / sizeof *forms; index++) {
        CHECK_EQ_STR(test, pace_with("{\"@path\":\"used\"}", forms[index]), unbound);
    }
    CHECK_EQ_STR(test, pace_with("\"@path\":\"used\"", "\"@path\":\"title\""), "part bar, value: this column is no share.\n");
    CHECK_EQ_STR(test, pace_with("\"@path\":\"used\"", "\"@path\":\"/pace/rows\""),
                 "part bar, value: \"/pace/rows\" starts at the top, but this part stands inside a list. Columns of its row: title, used, open.\n");
}

static void t_a_share_is_not_shown_as_text(ctest_t *test) {
    static const char *const shown = "a share is drawn by a PaceBar, not shown as text.\n";
    CHECK(test, screendoc_kit_holds(pace_with("\"@path\":\"title\"", "\"@path\":\"used\""), shown));
    CHECK(test, screendoc_kit_holds(pace_with("{\"@path\":\"title\"}",
                                              "{\"@call\":\"formatString\",\"args\":{\"value\":\"${used}\"}}"), shown));
    CHECK(test, screendoc_kit_holds(pace_with("\"weight\":2", "\"weight\":2,\"@accessibility\":{\"label\":{\"@path\":\"used\"}}"), shown));
}

static void t_the_words_of_a_bar_stand_in_the_screen(ctest_t *test) {
    static const char *const written = "part bar, label: is written in the screen, never taken from the data. Write \"\" for none.\n";
    CHECK_EQ_STR(test, pace_with("\"label\":\"\"", "\"label\":{\"@path\":\"title\"}"), written);
    CHECK_EQ_STR(test, pace_with("\"label\":\"\"", "\"label\":7"), written);
    CHECK_EQ_STR(test, pace_with("\"label\":\"\",", ""), "part bar: needs \"label\".\n");
    CHECK_EQ_STR(test, pace_with("\"label\":\"\"", "\"label\":\"evil.com\""),
                 "part bar, label: holds a web or e-mail address. A screen shows no addresses; a button can start an action instead.\n");
    CHECK_EQ_STR(test, pace_with("\"label\":\"\"", "\"label\":\"a\\u200bb\""), "part bar, label: holds hidden marks. Write plain letters.\n");
}

static void t_the_rest_of_a_bar_stays_closed(ctest_t *test) {
    static const char *const names[] = {"text", "due", "goal", "forecast"};
    for (size_t index = 0; index < sizeof names / sizeof *names; index++) {
        const char *fresh = screendoc_kit_joined("\"", names[index], "\":1,\"weight\":2");
        const char *head = screendoc_kit_joined("part bar, ", names[index], ": is not known here. Possible: ");
        CHECK_EQ_STR(test, pace_with("\"weight\":2", fresh), screendoc_kit_joined(head, "label, value, tone, weight.", "\n"));
    }
    CHECK(test, screendoc_kit_holds(pace_with("\"accent\"", "\"loud\""), "part bar, tone: is chosen by name"));
    CHECK_EQ_STR(test, pace_with("\"@catalogId\":\"io.github.simplesoftwareorg.jui.work.v1\",", ""),
                 "part bar: needs \"@catalogId\": io.github.simplesoftwareorg.jui.work.v1\n");
}

static const char *pace_bars(uint32_t count) {
    const char *ids = screendoc_kit_repeated(",\"b#\"", count);
    const char *root = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[", ids + 1, "]}");
    const char *bars = screendoc_kit_repeated(
        ",{\"id\":\"b#\",\"component\":\"PaceBar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.work.v1\",\"label\":\"\"}", count);
    return screendoc_kit_joined(root, bars, "");
}

static void t_twelve_bars_are_the_most(ctest_t *test) {
    CHECK_EQ_STR(test, pace_said(pace_bars(12)), "");
    CHECK_EQ_STR(test, pace_said(pace_bars(13)), "components: holds more than 12 PaceBar. Take bars out, or make a second screen.\n");
}

static uint64_t pace_found(const char *parts) {
    uint64_t found[SCREENDOC_SOURCES_MAX];
    if (strcmp(pace_said(parts), "") != 0) return UINT64_MAX;
    screendoc_feed feed = screendoc_kit_feed(pace_data);
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.pace"), found);
    return found[0];
}

static void t_a_bar_beside_the_words_hides_the_row_one_below_does_not(ctest_t *test) {
    CHECK_EQ_U64(test, pace_found(pace_good), 1);
    const char *beside = screendoc_kit_edited(pace_good, (screendoc_kit_edit){"\"line\",\"component\":\"Column\"",
                                                                              "\"line\",\"component\":\"Row\""});
    CHECK_EQ_U64(test, pace_found(beside), 0);
}

CTEST_SUITE("screendoc_pace", {"a_bar_in_a_list_is_a_screen", t_a_bar_in_a_list_is_a_screen},
            {"a_share_comes_only_from_a_share_column", t_a_share_comes_only_from_a_share_column},
            {"a_share_is_not_shown_as_text", t_a_share_is_not_shown_as_text},
            {"the_words_of_a_bar_stand_in_the_screen", t_the_words_of_a_bar_stand_in_the_screen},
            {"the_rest_of_a_bar_stays_closed", t_the_rest_of_a_bar_stays_closed},
            {"twelve_bars_are_the_most", t_twelve_bars_are_the_most},
            {"a_bar_beside_the_words_hides_the_row_one_below_does_not",
             t_a_bar_beside_the_words_hides_the_row_one_below_does_not})
